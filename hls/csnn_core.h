#ifndef CSNN_CORE_H
#define CSNN_CORE_H

#include <ap_int.h>
#include <hls_stream.h>

// Define the data type shared by both files
typedef ap_uint<8> data_t;

// Function Prototype
void hls_image_processor(hls::stream<data_t> &uart_stream, ap_uint<4> *led_output);

#endif