module uart_rx #(
    parameter CLK_FREQ = 125000000, // PYNQ-Z2 Clock
    parameter BAUD_RATE = 115200    // Standard Baud
) (
    input wire clk,
    input wire rx,              // Serial Input
    output reg [7:0] data_out,  // Parallel Byte Output
    output reg data_valid       // High for 1 cycle when data_out is valid
);

    localparam CLK_PER_BIT = CLK_FREQ / BAUD_RATE;
    localparam IDLE=0, START=1, DATA=2, STOP=3;
    
    reg [1:0] state = IDLE;
    reg [15:0] clk_cnt = 0;
    reg [2:0] bit_idx = 0;
    reg [7:0] shift_reg = 0;

    always @(posedge clk) begin
        data_valid <= 0;
        
        case (state)
            IDLE: begin
                clk_cnt <= 0;
                bit_idx <= 0;
                if (rx == 0) state <= START; // Start bit detected (Falling Edge)
            end
            
            START: begin
                // Wait half a bit period to sample in the middle
                if (clk_cnt == CLK_PER_BIT/2) begin
                    state <= DATA;
                    clk_cnt <= 0;
                end else clk_cnt <= clk_cnt + 1;
            end
            
            DATA: begin
                if (clk_cnt == CLK_PER_BIT) begin
                    clk_cnt <= 0;
                    shift_reg[bit_idx] <= rx; // Sample LSB first
                    if (bit_idx == 7) state <= STOP;
                    else bit_idx <= bit_idx + 1;
                end else clk_cnt <= clk_cnt + 1;
            end
            
            STOP: begin
                if (clk_cnt == CLK_PER_BIT) begin
                    state <= IDLE;
                    data_out <= shift_reg;
                    data_valid <= 1; // Assert Valid
                end else clk_cnt <= clk_cnt + 1;
            end
        endcase
    end
endmodule