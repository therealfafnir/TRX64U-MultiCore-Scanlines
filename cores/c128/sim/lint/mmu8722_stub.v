// lint stub: the port list of cores/c128/c128_mmu8722.vhd (entity mmu8722)
module mmu8722(input sys256k, osmode, cpumode, clk, reset, enable, cs_io, cs_lr, we, input [15:0] addr, input [7:0] di, output [7:0] dout,
  input d4080i, output d4080o, input exromi, output exromo, input gamei, output gameo, input fsdiri, output fsdiro,
  output c128_n, z80_n, output [1:0] rombank, output iosel, output [15:0] tAddr, output [1:0] cpuBank, output [1:0] vicBank);
endmodule
