// SPDX-License-Identifier: GPL-3.0-or-later
// U16 D4: the HDMI mode request, the picture's scale and their status, in the overlay window of the application (0x10140000, byte
// addresses 0x4Fxx; overlay.v decodes nothing there). Ported from TRX64U-MultiCore's host/mode_req.v (T164 WP7 there); this design is a
// C64-type core (c64_type = 1, a constant here) and adds the scale (U16 D3).
//   write 0x4F00  request = family * 6 + hdmi (scpu_hdmi_modes.vh). A value with bits 7:4 set or above 11 is refused; otherwise its family
//                 part is replaced by fam_v60 (mode_ctl cdce_v60, the System Mode) and the row so named must be locked (hm_locked: the
//                 seven rows of U16 D2), else it is refused. Refused: nothing changes, the CDCE is not touched.
//   write 0x4F01  scale: 0 Integer, 1 Fit, 2 Fill (U16 D3). Any other value is refused and nothing changes (it touches neither the
//                 counters nor the refused bit, which belong to 0x4F00). Taken into clk_pix and handed to the picture (scale_pix) at
//                 the next frame start (fstart): no restart of the synthesizer, the transmitters or mmcm_pix. Power-up 1 (Fit).
//   read  0x4F04  magic 0x48
//         0x4F05  version 3 (T222: this core's copy; U16 answers 1, the host's generic mode_req.v 2 since T265 P4; 2 = the scale register 0x4F01 / 0x4F0A exists;
//                 T227: 3 = the smoothing register 0x4F0B exists too)
//         0x4F06  {last request refused, A/V port present (T259 P5: a write of 0x4F0A is the A/V register), 0, c64_type = 1, row in use is locked, running, pix_locked, gt_ready}
//         0x4F07  the mode hdmi_timing runs (mode_q), 0..11
//         0x4F08  requests written to 0x4F00 (clk_sys count)
//         0x4F09  requests processed (clk50 count, crossed as 8 bits, so one read may be torn; equal to 0x4F08 = the refused bit is current)
//         0x4F0A  the scale in use (scale_pix), 0..2
//   write 0x4F0A  T259 P5: the A/V port (the host's register, host/mode_req.v): b1:0 mode (0 off, 1 RGB, 2 S-Video + composite, 3 off), b3:2 the
//                 standard (held, not used: the core's analogue output follows the VIC's raster, mono/c64scpu_avout.v). Write only here: a read of
//                 0x4F0A stays the scale (T222), so the version stays 3 (4 would claim the Frame follow register, app/video/videomode.cc);
//                 the app tells this write by bit 6 of 0x4F06, not by the version. It
//                 touches neither the counters, the refused bit nor the scale. Power-up 0x01 (RGB on, as the host's, T265 D9). T259 P7: b4 is the menu
//                 (av_menu: the pixel layer is shown, top.v then drives the A/V port from its scan-out), reset 0; b7:5 are not kept.
//   write 0x4F0B  T227 smoothing of the VIC picture: 0 Off, 1 On (any other value is refused and nothing changes). Taken in clk_pix at the next frame
//                 start like the scale (smooth_pix). Power-up 0 (Off).
//   read  0x4F0B  the smoothing in use (smooth_pix), 0..1
// A System Mode switch (fam_v60) moves the row to the other family; where the request's row does not exist there (800 x 600, hdmi 3,
// has no 50 Hz row) the family's first row, 576p, is taken, as the application maps it (U16 D5), so the synthesizer and the timing
// never get a row that is not in the table (MultiCore's mode_req.v has only the two 1080p rows locked and needs no such fallback).
//   write 0x4F0F  T306: rewinds the scanline table's write pointer to output row 0 (any value)
//   write 0x4F0D  T306: b5:0 = the value g of the row at the pointer (0 unchanged .. 63 nearly black: the picture of that active output row is
//                 multiplied by (64 - g) / 64), then the pointer steps on. Rows 0..1087 of the active area; the application writes all rows of the
//                 mode. A write takes effect at once (the row's value is read once per line, in its first pixels).
//   write/read 0x4F0E  T306: b0 = the table is in use (reset 0). Reads 0xB8 | b0: 0xB8 says "this gateware has the table" (the first version of T306
//                 read 0xB0 | strength and had no table).
// An accepted request (and any change of the effective row, e.g. the family bit of a System Mode switch) holds vm_rst for 8 clk50
// clocks: cdce_mode starts its two writes again, the transmitters follow (top.v gt_rst), the pixel clock moves, mmcm_pix relocks and
// hdmi_timing takes mode_pix while its reset is high. The connections to the overlay window are the write decode here and the read mux
// (rhit / rdata over overlay.v's rdata, one clk_sys after addr like overlay.v).
module mode_req #(
    parameter SCAN_BLOCK = 1             // T306: the scanline table in block RAM (half a tile); 0: distributed RAM, for a build with no tile free
) (
    output reg         scan_on = 1'b0,     // T306: the scanline table is in use (clk_sys)
    input  wire        t_ce,                // T306: hdmi_timing's pixel enable and counters (clk_pix), and the first active line
    input  wire [11:0] t_cx,
    input  wire [10:0] t_cy,
    input  wire [10:0] yact0,
    output wire [5:0]  scan_row,            // T306: clk_pix: the table's value of the output line on t_cy, from t_cx = 3 on (0 above the active area)
    input  wire        clk_sys,
    input  wire        we,
    input  wire [14:0] addr,
    input  wire [7:0]  wdata,
    output reg  [7:0]  rdata = 8'd0,
    output reg         rhit = 1'b0,        // rdata is this module's (addr one clock before was 0x4F04..0x4F0B)
    input  wire        clk50,
    input  wire        fam_v60,            // clk50: the System Mode's family (mode_ctl cdce_v60)
    output reg  [3:0]  vm_mode = 4'd2,     // clk50: the row the synthesizer is written for (to cdce_mode)
    output wire        vm_rst,             // clk50: restart cdce_mode
    input  wire        clk_pix,
    output reg  [3:0]  mode_pix = 4'd2,    // clk_pix: vm_mode, for hdmi_timing (taken while its rst is high)
    input  wire        fstart,             // clk_pix: a frame starts (one clock)
    output reg  [1:0]  scale_pix = 2'd1,   // clk_pix: the scale the picture uses, changes only at fstart
    output reg         smooth_pix = 1'b0,  // clk_pix: T227 the smoothing the picture uses, changes only at fstart
    input  wire        gt_ready,           // any clock
    input  wire        pix_locked,         // any clock
    input  wire        running,            // hdmi_timing.running (clk_pix)
    input  wire [3:0]  mode_q,             // hdmi_timing.mode_q (clk_pix)
    output wire [1:0]  av_mode,            // clk_sys: T259 P5 the A/V port's mode (0x4F0A b1:0)
    output wire        av_menu             // clk_sys: T259 P7 the menu is shown (0x4F0A b4, written by the app; write only like the rest)
);
`include "scpu_hdmi_modes.vh"
    // ---- clk_sys: the writes
    reg  [7:0] req_val = 8'd2;
    reg        req_tgl = 1'b0;
    reg  [7:0] wr_cnt = 8'd0;
    reg  [1:0] sc_val = 2'd1;
    reg        sc_tgl = 1'b0;
    reg        sm_val = 1'b0;
    reg        sm_tgl = 1'b0;
    always @(posedge clk_sys) begin
        if (we && addr == 15'h4F00) begin req_val <= wdata; req_tgl <= ~req_tgl; wr_cnt <= wr_cnt + 8'd1; end
        if (we && addr == 15'h4F01 && wdata < 8'd3) begin sc_val <= wdata[1:0]; sc_tgl <= ~sc_tgl; end
        if (we && addr == 15'h4F0B && wdata < 8'd2) begin sm_val <= wdata[0]; sm_tgl <= ~sm_tgl; end
    end
    reg  [4:0] av_reg = 5'b00001;
    always @(posedge clk_sys) if (we && addr == 15'h4F0A) av_reg <= wdata[4:0];
    assign av_menu = av_reg[4];
    assign av_mode = av_reg[1:0];

    // T306: the scanline table. One write port (the pointer), one read port (the line), as pal_ram.v's clocks: asynchronous groups.
    // The write reaches the table one clock later, from registers: the bus decode then ends in flip-flops and not in the RAM's enable
    // (c64scpu, 2026-12-15: the application's address register to the block RAM's ENARDEN, 11 levels, +0.024 ns).
    reg  [10:0] scan_wa = 11'd0, scan_wa_q = 11'd0;
    reg         scan_we_q = 1'b0;
    reg  [5:0]  scan_wd_q = 6'd0;
    wire        scan_we = we && addr == 15'h4F0D;
    always @(posedge clk_sys) begin
        scan_we_q <= scan_we; scan_wa_q <= scan_wa; scan_wd_q <= wdata[5:0];
        if (we && addr == 15'h4F0F) scan_wa <= 11'd0;
        else if (scan_we && scan_wa != 11'd2047) scan_wa <= scan_wa + 11'd1;
        if (we && addr == 15'h4F0E) scan_on <= wdata[0];
    end
    scan_lut #(.BLOCK(SCAN_BLOCK)) slut (.clk_w(clk_sys), .we(scan_we_q), .wa(scan_wa_q), .wd(scan_wd_q),
                                         .clk(clk_pix), .ce(t_ce), .cx(t_cx), .cy(t_cy), .yact0(yact0), .row(scan_row));

    // ---- clk50: take, check, hold
    (* ASYNC_REG = "TRUE" *) reg [2:0] tgl_s = 3'b000;
    reg  [3:0] req_m = 4'd2;              // the accepted request
    reg  [3:0] hold = 4'd0;
    reg  [7:0] ack_cnt = 8'd0;
    reg        refused = 1'b0;
    assign vm_rst = hold != 4'd0;
    wire [3:0] fam_off = fam_v60 ? 4'd6 : 4'd0;
    wire [3:0] c_row   = ((req_val[3:0] >= 4'd6) ? req_val[3:0] - 4'd6 : req_val[3:0]) + fam_off;
    wire       in_rng  = req_val[7:4] == 4'd0 && req_val[3:0] < 4'd12;
    wire       ok      = in_rng && hm_locked(c_row);
    wire       take    = tgl_s[2] != tgl_s[1];
    wire [3:0] req_n   = (take && ok) ? req_val[3:0] : req_m;
    wire [3:0] eff_c   = ((req_n >= 4'd6) ? req_n - 4'd6 : req_n) + fam_off;
    wire [3:0] eff_n   = hm_locked(eff_c) ? eff_c : fam_off;
    always @(posedge clk50) begin
        tgl_s <= {tgl_s[1:0], req_tgl};
        if (hold != 4'd0) hold <= hold - 4'd1;
        req_m <= req_n;
        if (take) begin ack_cnt <= ack_cnt + 8'd1; refused <= ~ok; end
        if ((take && ok) || eff_n != vm_mode) begin vm_mode <= eff_n; hold <= 4'd8; end
    end

    // ---- clk_pix: the mode for hdmi_timing, the scale at a frame start
    (* ASYNC_REG = "TRUE" *) reg [3:0] mp1 = 4'd2;
    (* ASYNC_REG = "TRUE" *) reg [2:0] sc_s = 3'b000;
    (* ASYNC_REG = "TRUE" *) reg [2:0] sm_s = 3'b000;
    reg        sm_req = 1'b0;
    reg  [1:0] sc_req = 2'd1;             // sc_val, taken a clock after its toggle arrived (it is stable from the toggle on)
    always @(posedge clk_pix) begin
        mp1 <= vm_mode; mode_pix <= mp1;
        sc_s <= {sc_s[1:0], sc_tgl};
        if (sc_s[2] != sc_s[1]) sc_req <= sc_val;
        sm_s <= {sm_s[1:0], sm_tgl};
        if (sm_s[2] != sm_s[1]) sm_req <= sm_val;
        if (fstart) begin scale_pix <= sc_req; smooth_pix <= sm_req; end
    end

    // ---- clk_sys: the status
    (* ASYNC_REG = "TRUE" *) reg [2:0] gt_s = 3'd0, pl_s = 3'd0, ru_s = 3'd0;
    (* ASYNC_REG = "TRUE" *) reg [3:0] mq_a = 4'd0, mq_b = 4'd0;
    (* ASYNC_REG = "TRUE" *) reg [7:0] ack_a = 8'd0, ack_b = 8'd0;
    (* ASYNC_REG = "TRUE" *) reg       ref_a = 1'b0, ref_b = 1'b0;
    (* ASYNC_REG = "TRUE" *) reg [1:0] sq_a = 2'd1, sq_b = 2'd1;
    (* ASYNC_REG = "TRUE" *) reg       sm_a = 1'b0, sm_b = 1'b0;
    always @(posedge clk_sys) begin
        gt_s <= {gt_s[1:0], gt_ready};
        pl_s <= {pl_s[1:0], pix_locked};
        ru_s <= {ru_s[1:0], running};
        mq_a <= mode_q; mq_b <= mq_a;
        ack_a <= ack_cnt; ack_b <= ack_a;
        ref_a <= refused; ref_b <= ref_a;
        sq_a <= scale_pix; sq_b <= sq_a;
        sm_a <= smooth_pix; sm_b <= sm_a;
        rhit <= addr[14:4] == 11'h4F0 && addr[3:0] >= 4'd4 && addr[3:0] <= 4'd11;
        if (addr == 15'h4F0E) rhit <= 1'b1;        // T306
        case (addr[3:0])
        4'd4: rdata <= 8'h48;
        4'd5: rdata <= 8'd3;
        4'd6: rdata <= {ref_b, 1'b1, 1'b0, 1'b1, hm_locked(mq_b), ru_s[2], pl_s[2], gt_s[2]};
        4'd7: rdata <= {4'd0, mq_b};
        4'd8: rdata <= wr_cnt;
        4'd10: rdata <= {6'd0, sq_b};
        4'd11: rdata <= {7'd0, sm_b};
        4'd14: rdata <= {7'b1011100, scan_on};  // T306: 0xB8 = the table is there, b0 = in use
        default: rdata <= ack_b;
        endcase
    end
endmodule

// T306: the scanline table: one 6-bit value per active output row, written by the application (clk_w), read once per output line in the
// pixel clock. The row's address is taken at cx = 0 (cy - yact0), the value read at cx = 1 and held from cx = 2 on: `row` is stable long before
// the consumers take it (pix_layer.v at its cx 24, the SuperCPU's vic_scaler.v at cx 16). Above the active area it is 0. The two clocks are
// asynchronous groups: a write while its row is read can show a torn value on that one line.
// ROWS = 1088 covers every mode (1080 lines at most). BLOCK = 1: half a block RAM tile; 0: distributed RAM (about 1088 x 6 bits of LUT RAM).
module scan_lut #(
    parameter BLOCK = 1
) (
    input  wire        clk_w,
    input  wire        we,
    input  wire [10:0] wa,
    input  wire [5:0]  wd,
    input  wire        clk,
    input  wire        ce,
    input  wire [11:0] cx,
    input  wire [10:0] cy,
    input  wire [10:0] yact0,
    output reg  [5:0]  row = 6'd0
);
    localparam ROWS = 1088;
    reg [10:0] ra = 11'd0;
    reg        act = 1'b0;
    reg [5:0]  q = 6'd0;
    integer    i;
    generate if (BLOCK) begin : g_blk
        (* ram_style = "block" *) reg [5:0] mem [0:ROWS-1];
        initial for (i = 0; i < ROWS; i = i + 1) mem[i] = 6'd0;
        always @(posedge clk_w) if (we && wa < ROWS) mem[wa] <= wd;
        always @(posedge clk) if (ce && cx == 12'd1) q <= mem[ra];
    end else begin : g_lut
        (* ram_style = "distributed" *) reg [5:0] mem [0:ROWS-1];
        initial for (i = 0; i < ROWS; i = i + 1) mem[i] = 6'd0;
        always @(posedge clk_w) if (we && wa < ROWS) mem[wa] <= wd;
        always @(posedge clk) if (ce && cx == 12'd1) q <= mem[ra];
    end endgenerate
    always @(posedge clk) if (ce) begin
        if (cx == 12'd0) begin
            ra  <= cy - yact0;
            act <= cy >= yact0;
        end
        if (cx == 12'd2) row <= act ? q : 6'd0;
    end
endmodule
