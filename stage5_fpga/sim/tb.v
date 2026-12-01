`timescale 1ns/1ps
module tb; reg clk=0; always #10 clk=~clk;
reg sck=0, ss=1, mosi=0; wire miso, led, en;
spi_echo dut(.clk(clk),.clk_en(en),.spi_sck(sck),.spi_ss_n(ss),.spi_mosi(mosi),.spi_miso(miso),.LED(led));
integer i,k,err=0; reg [7:0] tx[0:9], rx;
task xfer(input [7:0] b, output [7:0] r); integer j; begin
 for (j=7;j>=0;j=j-1) begin mosi=b[j]; #250 sck=1; r[j]=miso; #250 sck=0; end end endtask
initial begin #500;
 for (k=0;k<3;k=k+1) begin
  tx[0]= k==1 ? 8'h4C : (k==2 ? 8'h54 : 8'h45); for(i=1;i<10;i=i+1) tx[i]=i*37+k;
  if (k==1) tx[1]=8'h01;
  ss=0; #1000;
  for(i=0;i<10;i=i+1) begin xfer(tx[i],rx);
    if (i==0) $display("frame %0d status %h",k,rx); else if (rx!==tx[i-1]+8'd1) begin err=err+1; $display("ERR %0d %h exp %h",i,rx,tx[i-1]+8'd1); end end
  ss=1; #1000; $display("led=%b",led); end
 $display("errors=%0d",err); $finish; end
endmodule
