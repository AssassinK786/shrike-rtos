// Stage 5 SPI slave (mode 0, MSB first), sampled with the 50 MHz oscillator.
// Frame = CS low .. CS high. Byte 0 is a command; MISO byte 0 = status {7'b1010010, led}.
// MISO byte k (k>=1) = MOSI byte (k-1) + 1, so integrity is checkable byte by byte.
// Commands: 0x45 'E' echo only; 0x4C 'L' byte 1 bit 0 -> LED; 0x54 'T' toggle LED.
// No reset pin (Shrike-Fi has no spare line): registers start from init values.
module spi_echo (
    input  wire clk,
    output wire clk_en,
    input  wire spi_sck,
    input  wire spi_ss_n,
    input  wire spi_mosi,
    output wire spi_miso,
    output reg  LED = 1'b0
);
    assign clk_en = 1'b1;
    reg [2:0] sck_s = 3'b000, ss_s = 3'b111;
    reg [1:0] mosi_s = 2'b00;
    always @(posedge clk) begin
        sck_s  <= {sck_s[1:0], spi_sck};
        ss_s   <= {ss_s[1:0], spi_ss_n};
        mosi_s <= {mosi_s[0], spi_mosi};
    end
    wire sck_rise = ~sck_s[2] &  sck_s[1];
    wire sck_fall =  sck_s[2] & ~sck_s[1];
    wire ss_fall  =  ss_s[2]  & ~ss_s[1];
    wire active   = ~ss_s[1];

    reg [2:0] bitcnt = 3'd0;
    reg [6:0] rx_sr  = 7'd0;
    reg [7:0] cmd    = 8'd0;
    reg [7:0] tx_nxt = 8'd0;
    reg [7:0] tx_sr  = 8'd0;
    reg       first  = 1'b1;   // next completed byte is the command byte
    reg       second = 1'b0;   // next completed byte is byte 1
    wire [7:0] rx_byte = {rx_sr, mosi_s[1]};

    always @(posedge clk) begin
        if (!active) begin
            bitcnt <= 3'd0; first <= 1'b1; second <= 1'b0;
        end else if (sck_rise) begin
            rx_sr  <= rx_byte[6:0];
            bitcnt <= bitcnt + 3'd1;
            if (bitcnt == 3'd7) begin
                tx_nxt <= rx_byte + 8'd1;
                first  <= 1'b0;
                second <= first;
                if (first) begin
                    cmd <= rx_byte;
                    if (rx_byte == 8'h54) LED <= ~LED;
                end else if (second && cmd == 8'h4C) LED <= rx_byte[0];
            end
        end
        if (ss_fall)                            tx_sr <= {7'b1010010, LED};
        else if (active && sck_fall)            tx_sr <= (bitcnt == 3'd0) ? tx_nxt : {tx_sr[6:0], 1'b0};
    end
    assign spi_miso = tx_sr[7];
endmodule
