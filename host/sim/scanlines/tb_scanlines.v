`timescale 1ns/1ps
// T306 S3: the scanline table and its registers (mode_req.v, scan_lut): 0x4F0F rewinds the pointer, 0x4F0D writes a row and steps on,
// 0x4F0E b0 switches the table on and reads 0xB8 | b0. The value of an output line is out from cx = 3 of that line and stays to the
// line's end; above the active area it is 0. Both builds of the table (block RAM, distributed RAM) run side by side, the second one
// with a pixel enable every third clock. The pixel arithmetic is host/sim/pixscale's (kind scan).
module tb_scanlines;
    reg clk = 0;
    always #5 clk = ~clk;
    reg we = 0;
    reg [14:0] addr = 0;
    reg [7:0] data = 0;
    localparam [10:0] YA = 11'd3;
    localparam integer HT = 40, VT = 30, ROWS = VT - 3;

    // the mode's counters: the first on every clock, the second on its enable
    reg [11:0] x1 = 0, x3 = 0;
    reg [10:0] y1 = 0, y3 = 0;
    reg [1:0]  ph = 0;
    wire       ce3 = ph == 2'd2;
    always @(posedge clk) begin
        ph <= ce3 ? 2'd0 : ph + 2'd1;
        x1 <= (x1 == HT - 1) ? 12'd0 : x1 + 12'd1;
        if (x1 == HT - 1) y1 <= (y1 == VT - 1) ? 11'd0 : y1 + 11'd1;
        if (ce3) begin
            x3 <= (x3 == HT - 1) ? 12'd0 : x3 + 12'd1;
            if (x3 == HT - 1) y3 <= (y3 == VT - 1) ? 11'd0 : y3 + 11'd1;
        end
    end

    wire [7:0] rd_b, rd_l;
    wire hit_b, hit_l, on_b, on_l;
    wire [5:0] row_b, row_l;
    mode_req #(.SCAN_BLOCK(1)) blk (.clk_sys(clk), .we(we), .addr(addr), .wdata(data), .rdata(rd_b), .rhit(hit_b),
        .clk50(clk), .c64_type(1'b0), .fam_v60(1'b0), .clk_pix(clk), .gt_ready(1'b0), .pix_locked(1'b0), .running(1'b0),
        .mode_q(4'd0), .scan_on(on_b), .t_ce(1'b1), .t_cx(x1), .t_cy(y1), .yact0(YA), .scan_row(row_b));
    mode_req #(.SCAN_BLOCK(0)) lut (.clk_sys(clk), .we(we), .addr(addr), .wdata(data), .rdata(rd_l), .rhit(hit_l),
        .clk50(clk), .c64_type(1'b0), .fam_v60(1'b0), .clk_pix(clk), .gt_ready(1'b0), .pix_locked(1'b0), .running(1'b0),
        .mode_q(4'd0), .scan_on(on_l), .t_ce(ce3), .t_cx(x3), .t_cy(y3), .yact0(YA), .scan_row(row_l));

    reg [5:0] want [0:ROWS-1];
    integer errors = 0, checked = 0, i;
    reg armed = 0;
    always @(negedge clk) if (armed) begin
        if (x1 >= 3) begin
            checked = checked + 1;
            if (row_b !== (y1 >= YA ? want[y1 - YA] : 6'd0)) begin
                errors = errors + 1;
                if (errors < 6) $display("FAIL block RAM line %0d cx %0d: %0d", y1, x1, row_b);
            end
        end
        if (x3 >= 3) begin
            checked = checked + 1;
            if (row_l !== (y3 >= YA ? want[y3 - YA] : 6'd0)) begin
                errors = errors + 1;
                if (errors < 6) $display("FAIL distributed RAM line %0d cx %0d: %0d", y3, x3, row_l);
            end
        end
    end

    task wr(input [14:0] a, input [7:0] d);
        begin @(negedge clk); addr = a; data = d; we = 1; @(negedge clk); we = 0; end
    endtask
    task expect_reg(input [7:0] value);
        begin
            @(negedge clk); addr = 15'h4F0E; @(negedge clk);
            if (!hit_b || !hit_l || rd_b !== value || rd_l !== value) begin
                errors = errors + 1; $display("FAIL 0x4F0E reads %h / %h, want %h", rd_b, rd_l, value);
            end
        end
    endtask
    task frames(input integer n);
        // from a frame start of the slower counter, n of its frames (the faster one runs three times as many)
        begin
            armed = 0;
            while (!(x3 == 0 && y3 == 0 && ce3)) @(negedge clk);
            repeat (4 * HT * 3) @(negedge clk);         // both tables have read every row since the last write
            while (!(x3 == 0 && y3 == 0 && ce3)) @(negedge clk);
            armed = 1;
            repeat (n * HT * VT * 3) @(negedge clk);
            armed = 0;
        end
    endtask

    initial begin
        for (i = 0; i < ROWS; i = i + 1) want[i] = 6'd0;
        repeat (4) @(negedge clk);
        expect_reg(8'hB8);
        if (on_b || on_l) begin errors = errors + 1; $display("FAIL the table is on after reset"); end
        frames(1);                                      // an unwritten table reads 0
        wr(15'h4F0F, 8'h00);
        for (i = 0; i < ROWS; i = i + 1) begin
            want[i] = (i * 5 + 1) % 64;
            wr(15'h4F0D, {2'b11, want[i]});             // bits 7:6 are not kept
        end
        wr(15'h4F0E, 8'h01);
        expect_reg(8'hB9);
        if (!on_b || !on_l) begin errors = errors + 1; $display("FAIL the table is not on"); end
        frames(2);
        // a rewind starts at row 0 again; the rows behind the pointer keep their values
        wr(15'h4F0F, 8'hFF);
        want[0] = 6'd63; wr(15'h4F0D, 8'd63);
        want[1] = 6'd0;  wr(15'h4F0D, 8'd0);
        frames(2);
        wr(15'h4F0E, 8'hFE);                            // only bit 0 counts
        expect_reg(8'hB8);
        if (on_b || on_l) begin errors = errors + 1; $display("FAIL the table is still on"); end
        if (errors != 0 || checked < 1000) begin $display("FAIL HDMI scanlines: %0d errors, %0d checks", errors, checked); $fatal(1); end
        $display("PASS HDMI scanlines (%0d checks)", checked);
        $finish;
    end
endmodule
