#include "csnn_core.h" // Include the core directly for sim, or use header
#include "test_data.h"   // Contains the raw test_img_784 and EXPECTED_LABEL
#include <hls_stream.h>
#include <iostream>

// Use the same types as the core
typedef ap_uint<8> data_t;

int main() {
    std::cout << "--- Starting HLS Image Processor Test ---" << std::endl;

    // 1. Declare Inputs/Outputs
    hls::stream<data_t> uart_stream_tb;
    ap_uint<4> led_output_tb = 0;

    // 2. Prepare Data (Mimic UART Receiving Bytes)
    std::cout << "Streaming " << 784 << " bytes to accelerator..." << std::endl;
    for (int i = 0; i < 784; i++) {
        // Write raw grayscale byte from header file into the stream
        uart_stream_tb.write(test_img_784[i]);
    }

    // 3. Run the Accelerator (Design Under Test)
    // The function will consume the stream, process the image, and update LED
    hls_image_processor(uart_stream_tb, &led_output_tb);

    // 4. Validate Results
    int predicted_digit = (int)led_output_tb;
    
    std::cout << "\n--------------------------------------------" << std::endl;
    std::cout << "Test Vector Label : " << EXPECTED_LABEL << std::endl;
    std::cout << "HLS Predicted LED : " << predicted_digit << std::endl;
    std::cout << "--------------------------------------------" << std::endl;

    if (predicted_digit == EXPECTED_LABEL) {
        std::cout << "✅ TEST PASSED: Hardware output matches Python." << std::endl;
        return 0; // Success
    } else {
        std::cout << "❌ TEST FAILED: Output mismatch." << std::endl;
        return 1; // Failure
    }
}