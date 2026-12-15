// T164 WP7 (G2, all cores): the HDMI mode request and its status, in the overlay window of the application (0x10144xxx, byte addresses 0x4Fxx).
//   write 0x4F00  request = family * 6 + hdmi (hdmi_modes_amiga.vh). A value with bits 7:4 set, above 11, or not a row of the table (hm_valid 0:
//                 family 0 with hdmi 3..5) is refused: nothing changes, the CDCE is not touched. A C64-type core (c64_type = 1) is held to
//                 its family: the family part of the request is replaced by fam_v60 (mode_ctl cdce_v60, the System Mode) and only a locked
//                 row (hm_locked, the 1080p rows) is accepted. A frame-buffer core (c64_type = 0) gets the request as it is.
//   read  0x4F04  magic 0x48
//         0x4F05  version 1 (4 in the Amiga copies: T234 adds 0x4F02 / 0x4F0C, below)
//         0x4F06  {last request refused, A/V port present (T259 P6: 0x4F0A is the A/V register), A/V colour setting present (T259 D32: b6:5), c64_type, row in use is locked, running, pix_locked, gt_ready}
//         0x4F07  the mode hdmi_timing runs (mode_q), 0..11
//         0x4F08  requests written (clk_sys count)
//         0x4F09  requests processed (clk50 count, crossed as 8 bits, so one read may be torn; equal to 0x4F08 = the refused bit is current)
//   write/read 0x4F0A  A/V port (T265 P4, T259 P5, P6): b1:0 mode (0 off, 1 RGB, 2 S-Video: luma on G, chroma on B, composite on R at once; 3
//                  reserved: reads back and switches the output off), b3:2 standard (held and read back, not used: PAL or NTSC is the machine's
//                  rate, hdmi_out.v av_v60, T259 D8), b6:5 colour system (T259 D32: 0 Auto, 1 NTSC, 2 PAL, 3 as 0; the rate stays the machine's), b4 and b7 read 0 (T259 D30: the A/V port always shows the frame buffer's scan-out; the app's old menu bit b4 is dropped).
//                  Reset value 0x01 (RGB on, T265 D9), held in clk_sys (av_mode / av_std). This copy (a large core): the register starts at its
//                  reset value with the bitstream; hdmi_out.v's av_rgb takes the mode.
// T234 (the Amiga copies only; redo 2026-11-17: the default path is the one of before T188): write 0x4F02 bit 0 = Frame follow (0 Off, the power-up
//   value; 1 On); read 0x4F0C = the value taken. Off: every row is the host's own, rows 0..2 included, and the power-up row is 2, exactly as before
//   T188. On: a request for row 0, 1 or 2 (the 50 Hz television rows) runs T188's Amiga rows 12, 13, 14 of hdmi_modes_amiga.vh, on which hdmi_timing
//   follows the core. 0x4F07 reports the requested row (0..2) either way. A change of the value is a change of the effective row: the CDCE is
//   written again and the timing generator restarts like after a request. The version byte (0x4F05) is 4.
//   write 0x4F0F  T306: rewinds the scanline table's write pointer to output row 0 (any value)
//   write 0x4F0D  T306: b5:0 = the value g of the row at the pointer (0 unchanged .. 63 nearly black: the picture of that active output row is
//                 multiplied by (64 - g) / 64), then the pointer steps on. Rows 0..1087 of the active area; the application writes all rows of the
//                 mode. A write takes effect at once (the row's value is read once per line, in its first pixels).
//   write/read 0x4F0E  T306: b0 = the table is in use (reset 0). Reads 0xB8 | b0: 0xB8 says "this gateware has the table" (the first version of T306
//                 read 0xB0 | strength and had no table).
// An accepted request (and any change of the effective row, e.g. the family bit) holds vm_rst for 8 clk50 clocks: cdce_mode starts its two
// writes again, the transmitters follow (top.v), the pixel clock moves, mmcm_pix relocks and hdmi_timing takes mode_pix while its reset is high.
// The connections to the overlay window are the write decode here and the read mux (rhit / rdata over overlay.v's rdata, one clk_sys after
// addr like overlay.v); overlay.v itself is not touched.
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
    output reg         rhit = 1'b0,        // rdata is this module's (addr one clock before was 0x4F04..0x4F09)
    input  wire        clk50,
    input  wire        c64_type,           // static: the core is held to the VIC frame lock
    input  wire        fam_v60,            // clk50: the System Mode's family (mode_ctl cdce_v60)
    output reg  [3:0]  vm_mode = 4'd2,     // clk50: the row the synthesizer is written for (to cdce_mode)
    output wire        vm_rst,             // clk50: restart cdce_mode
    input  wire        clk_pix,
    output reg  [3:0]  mode_pix = 4'd2,    // clk_pix: vm_mode, for hdmi_timing (taken while its rst is high)
    input  wire        gt_ready,           // any clock
    input  wire        pix_locked,         // any clock
    input  wire        running,            // hdmi_timing.running (clk_pix)
    input  wire [3:0]  mode_q,              // hdmi_timing.mode_q (clk_pix)
    output wire [1:0]  av_mode,             // clk_sys: A/V port mode (0 off, 1 RGB, 2 S-Video, 3 off)
    output wire [1:0]  av_col,              // clk_sys: A/V colour system (T259 D32: 0 Auto, 1 NTSC, 2 PAL, 3 as 0; b6:5 of 0x4F0A)
    output wire [1:0]  av_std                // clk_sys: A/V standard (held, not used: T259 D8)
);
`include "hdmi_modes_amiga.vh"   // T234: a name of its own - Vivado runs in host/, where host/hdmi_modes.vh (no rows 12..14) would be found first
    // ---- clk_sys: the write
    reg  [7:0] req_val = 8'd2;
    reg        req_tgl = 1'b0;
    reg  [7:0] wr_cnt = 8'd0;
    reg        fol = 1'b0;                // T234: Frame follow, Off at power-up
    always @(posedge clk_sys) begin
        if (we && addr == 15'h4F00) begin req_val <= wdata; req_tgl <= ~req_tgl; wr_cnt <= wr_cnt + 8'd1; end
        if (we && addr == 15'h4F02) fol <= wdata[0];
    end
    reg  [6:0] av_reg = 7'b0000001;       // T265 D9: RGB on at power-on; b6:5 the colour system (T259 D32); b4 is not kept
    always @(posedge clk_sys) if (we && addr == 15'h4F0A) av_reg <= {wdata[6:5], 1'b0, wdata[3:0]};
    assign av_mode = av_reg[1:0];
    assign av_std  = av_reg[3:2];
    assign av_col  = av_reg[6:5];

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
    reg  [3:0] req_m = 4'd2;              // the accepted request (the requested row, not the effective one)
    reg  [3:0] hold = 4'd0;
    reg  [7:0] ack_cnt = 8'd0;
    reg        refused = 1'b0;
    assign vm_rst = hold != 4'd0;
    wire [3:0] fam_off = fam_v60 ? 4'd6 : 4'd0;
    wire [3:0] c_row   = ((req_val[3:0] >= 4'd6) ? req_val[3:0] - 4'd6 : req_val[3:0]) + fam_off;
    wire       in_rng  = req_val[7:4] == 4'd0 && req_val[3:0] < 4'd12;
    wire       ok      = in_rng && (c64_type ? hm_locked(c_row) : hm_valid(req_val[3:0]));
    wire       take    = tgl_s[2] != tgl_s[1];
    wire [3:0] req_n   = (take && ok) ? req_val[3:0] : req_m;
    wire [3:0] eff_r   = c64_type ? (((req_n >= 4'd6) ? req_n - 4'd6 : req_n) + fam_off) : req_n;
    (* ASYNC_REG = "TRUE" *) reg [1:0] fol_s = 2'b00;
    wire [3:0] eff_n   = (fol_s[1] && eff_r < 4'd3) ? eff_r + 4'd12 : eff_r;      // T234: On = T188's Amiga rows 12..14; Off = the host's rows as they are
    always @(posedge clk50) begin
        tgl_s <= {tgl_s[1:0], req_tgl};
        fol_s <= {fol_s[0], fol};
        if (hold != 4'd0) hold <= hold - 4'd1;
        req_m <= req_n;
        if (take) begin ack_cnt <= ack_cnt + 8'd1; refused <= ~ok; end
        if ((take && ok) || eff_n != vm_mode) begin vm_mode <= eff_n; hold <= 4'd8; end
    end

    // ---- clk_pix: the mode for hdmi_timing
    (* ASYNC_REG = "TRUE" *) reg [3:0] mp1 = 4'd2;
    always @(posedge clk_pix) begin mp1 <= vm_mode; mode_pix <= mp1; end

    // ---- clk_sys: the status
    (* ASYNC_REG = "TRUE" *) reg [2:0] gt_s = 3'd0, pl_s = 3'd0, ru_s = 3'd0;
    (* ASYNC_REG = "TRUE" *) reg [3:0] mq_a = 4'd0, mq_b = 4'd0;
    (* ASYNC_REG = "TRUE" *) reg [7:0] ack_a = 8'd0, ack_b = 8'd0;
    (* ASYNC_REG = "TRUE" *) reg       ref_a = 1'b0, ref_b = 1'b0;
    wire [3:0] mq_row = (mq_b >= 4'd12) ? mq_b - 4'd12 : mq_b;             // T234: the requested row, whichever table row runs it
    always @(posedge clk_sys) begin
        gt_s <= {gt_s[1:0], gt_ready};
        pl_s <= {pl_s[1:0], pix_locked};
        ru_s <= {ru_s[1:0], running};
        mq_a <= mode_q; mq_b <= mq_a;
        ack_a <= ack_cnt; ack_b <= ack_a;
        ref_a <= refused; ref_b <= ref_a;
        rhit <= addr[14:4] == 11'h4F0 && ((addr[3:0] >= 4'd4 && addr[3:0] <= 4'd10) || addr[3:0] == 4'd12);
        if (addr == 15'h4F0E) rhit <= 1'b1;        // T306
        case (addr[3:0])
        4'd4: rdata <= 8'h48;
        4'd5: rdata <= 8'd4;
        4'd6: rdata <= {ref_b, 1'b1, 1'b1, c64_type, hm_locked(mq_b), ru_s[2], pl_s[2], gt_s[2]};
        4'd10: rdata <= {1'b0, av_reg};
        4'd7: rdata <= {4'd0, mq_row};
        4'd8: rdata <= wr_cnt;
        4'd12: rdata <= {7'd0, fol};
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
