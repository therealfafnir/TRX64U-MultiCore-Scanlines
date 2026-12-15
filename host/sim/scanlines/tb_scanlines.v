`timescale 1ns/1ps
// T306 S2: common register, VIC attenuation and frame-buffer row recurrence.
module tb_scanlines;
    reg clk = 0;
    always #5 clk = ~clk;
    reg we = 0;
    reg [7:0] data = 0;
    wire [7:0] readback;
    wire hit;
    wire [2:0] config_out;
    mode_req request (.clk_sys(clk), .we(we), .addr(15'h4F0E), .wdata(data),
                      .rdata(readback), .rhit(hit), .clk50(clk), .c64_type(1'b0),
                      .fam_v60(1'b0), .clk_pix(clk), .gt_ready(1'b0),
                      .pix_locked(1'b0), .running(1'b0), .mode_q(4'd0), .scan_cfg(config_out));

    wire [23:0] vic_rgb;
    wire vic_de, vic_hs, vic_vs;
    wire [11:0] vic_x;
    wire [10:0] vic_y;
    vic_scaler vic (.clk(clk), .scan(1'b1), .scan_cfg(config_out), .rgb(vic_rgb),
        .de(vic_de), .hs(vic_hs), .vs(vic_vs), .cx(vic_x), .cy(vic_y));
    reg [11:0] x = 0;
    reg [10:0] y = 0;
    reg [10:0] out_height = 5;
    reg signed [14:0] vd1 = -3, vd2 = -8;
    wire [23:0] fb_rgb;
    wire [25:0] fb_ctl;
    pix_layer #(.SMOOTH(0)) fb (.clk_sys(clk), .we(1'b0), .re(1'b0), .clk(clk),
        .ce(1'b1), .scan_cfg(config_out[1:0]), .rgb_in(24'h102030),
        .de_in(x >= 32), .hs_in(x < 10), .vs_in(y == 0), .cx_in(x), .cy_in(y),
        .rgb(fb_rgb), .de(fb_ctl[25]), .hs(fb_ctl[24]), .vs(fb_ctl[23]),
        .cx(fb_ctl[22:11]), .cy(fb_ctl[10:0]));

    task set_strength(input [7:0] value);
        begin
            @(negedge clk); we = 1; data = value;
            @(negedge clk); we = 0;
            repeat (5) @(negedge clk);
            if (!hit || readback !== (8'hB4 | value)) $fatal(1, "scanline register: %h", readback);
        end
    endtask

    task check_frame(input integer height, input [23:0] dark);
        integer line, col;
        reg [23:0] expected;
        begin
            out_height = height; vd1 = 2 - height; vd2 = 2 - 2*height;
            for (line = 0; line < height+2; line = line+1) begin
                for (col = 0; col < 80; col = col+1) begin
                    @(negedge clk); x = col; y = line;
                    if (col == 65 && line >= 1 && line <= height) begin
                        expected = (height > 2 && (line == (height+1)/2 || line == height)) ? dark : 24'hC08040;
                        if (fb_rgb !== expected) $fatal(1, "frame-buffer %0d rows, line %0d: %h expected %h", height, line, fb_rgb, expected);
                        if (fb_ctl !== {3'b100, 12'd56, y}) $fatal(1, "control timing changed: %h", fb_ctl);
                    end
                end
            end
        end
    endtask

    initial begin
        force vic.s2_edge = 0; force vic.s2_win = 1; force vic.s2_last = 1;
        force vic.pal_rgb = 24'hC08040;
        // Supply a flat, opaque source at E5. The production row recurrence and blend remain active.
        force fb.f_en = 1; force fb.f_ys = 1; force fb.f_oh = out_height;
        force fb.f_vd0 = 2; force fb.f_vd1 = vd1; force fb.f_vd2 = vd2;
        force fb.f_ga = 256; force fb.f_vsm = 0; force fb.fg888 = 24'hC08040; force fb.on5 = 1;
        repeat (5) @(negedge clk);
        if (!hit || readback !== 8'hB0 || vic_rgb !== 24'h302010) $fatal(1, "legacy scanline path");
        set_strength(0);
        if (vic_rgb !== 24'hC08040) $fatal(1, "VIC bypass");
        check_frame(5, 24'hC08040);
        set_strength(1);
        if (vic_rgb !== 24'h906030) $fatal(1, "VIC Soft");
        check_frame(4, 24'h906030);
        set_strength(2);
        if (vic_rgb !== 24'h604020) $fatal(1, "VIC Medium");
        check_frame(5, 24'h604020);
        check_frame(2, 24'h604020);
        force fb.on5 = 0;
        repeat (12) @(negedge clk);
        if (fb_rgb !== 24'h102030) $fatal(1, "background was filtered");
        force vic.s2_last = 0;
        repeat (2) @(negedge clk);
        if (vic_rgb !== 24'hC08040) $fatal(1, "VIC undimmed row");
        // Change colour and every raster control on adjacent pixels to expose a one-clock slip.
        force vic.s2_ctl = 3'b110; force vic.s2_h = 12'd100; force vic.s2_v = 11'd200;
        force vic.pal_rgb = 24'hA06020; force vic.s2_last = 1;
        @(negedge clk);
        force vic.s2_ctl = 3'b001; force vic.s2_h = 12'd101; force vic.s2_v = 11'd201;
        force vic.pal_rgb = 24'hC08040; force vic.s2_last = 0;
        @(negedge clk);
        if ({vic_de, vic_hs, vic_vs, vic_x, vic_y, vic_rgb} !==
            {3'b110, 12'd100, 11'd200, 24'h503010}) $fatal(1, "VIC dim pixel alignment");
        @(negedge clk);
        if ({vic_de, vic_hs, vic_vs, vic_x, vic_y, vic_rgb} !==
            {3'b001, 12'd101, 11'd201, 24'hC08040}) $fatal(1, "VIC bright pixel alignment");
        $display("PASS HDMI scanlines");
        $finish;
    end
endmodule
