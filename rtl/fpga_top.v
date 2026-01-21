module fpga_top(
    input wire sys_clk,    // 125 MHz (H16)
    input wire uart_rxd,   // UART RX Pin (PMOD Y18)
    output wire [3:0] leds // Result Output
);

    // Internal Wires
    wire [7:0] rx_data;
    wire rx_valid;
    wire hls_ready;

    // 1. Instantiate UART Receiver
    uart_rx #(.CLK_FREQ(125000000), .BAUD_RATE(115200)) u_rx (
        .clk(sys_clk),
        .rx(uart_rxd),
        .data_out(rx_data),
        .data_valid(rx_valid)
    );

    // 2. Instantiate HLS IP
    // Note: AXI Stream interfaces often use TDATA, TVALID, TREADY naming conventions
    hls_image_processor_0 u_hls (
        .ap_clk(sys_clk),
        .ap_rst_n(1), // Active High Reset (Tied to 0 for continuous op)
        
        // Stream Interface Mapping
        .uart_stream_TVALID(rx_valid),  // Valid signal from UART
        .uart_stream_TREADY(hls_ready), // Backpressure (ignored here as UART is slow)
        .uart_stream_TDATA(rx_data),    // Data byte from UART
        
        // LED Output
        .led_output(leds)
    );

endmodule