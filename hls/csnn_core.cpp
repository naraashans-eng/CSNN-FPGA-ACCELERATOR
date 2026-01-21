#include "weights.h"
#include <ap_int.h>
#include <hls_stream.h> // Required for Stream interface

// Types
typedef ap_uint<8> data_t; // Raw Grayscale (0-255)
typedef ap_int<32> acc_t;
typedef ap_uint<1> spike_t;

#define NUM_STEPS 25
#define V_THRESH 142 
#define BETA_NUM 230

// --- LIF NODE (Standard) ---
spike_t lif_node(acc_t sum, acc_t &mem) {
#pragma HLS INLINE
    mem = (mem * BETA_NUM + 128) >> 8; 
    mem += sum;
    if (mem > V_THRESH) {
        mem -= V_THRESH; 
        return 1;
    }
    return 0;
}

// --------------------------------------------------------
// Layer 1: Conv 28x28 -> 24x24
// --------------------------------------------------------
void layer1_conv_lif(spike_t input[1][28][28], spike_t output[12][24][24], acc_t mem[12][24][24]) {
    for (int r = 0; r < 24; r++) {
        for (int c = 0; c < 24; c++) {
            for (int f = 0; f < 12; f++) {
                acc_t sum = conv1_b[f];
                for (int kr = 0; kr < 5; kr++) {
                    for (int kc = 0; kc < 5; kc++) {
                        if (input[0][r + kr][c + kc]) {
                            sum += conv1_w[(f * 25) + (kr * 5) + kc];
                        }
                    }
                }
                output[f][r][c] = lif_node(sum, mem[f][r][c]);
            }
        }
    }
}

// --------------------------------------------------------
// Layer 1: Pool 24x24 -> 12x12
// --------------------------------------------------------
void layer1_pool(spike_t input[12][24][24], spike_t output[12][12][12]) {
    for(int ch=0; ch<12; ch++) {
        for(int r=0; r<12; r++) {
            for(int c=0; c<12; c++) {
                output[ch][r][c] = (input[ch][r*2][c*2] | input[ch][r*2+1][c*2] | 
                                    input[ch][r*2][c*2+1] | input[ch][r*2+1][c*2+1]);
            }
        }
    }
}

// --------------------------------------------------------
// Layer 2: Conv 12x12 -> 8x8
// --------------------------------------------------------
void layer2_conv_lif(spike_t input[12][12][12], spike_t output[32][8][8], acc_t mem[32][8][8]) {
    for (int r = 0; r < 8; r++) {
        for (int c = 0; c < 8; c++) {
            for (int f = 0; f < 32; f++) {
                acc_t sum = conv2_b[f];
                for (int ch = 0; ch < 12; ch++) {
                    for (int kr = 0; kr < 5; kr++) {
                        for (int kc = 0; kc < 5; kc++) {
                            if (input[ch][r + kr][c + kc]) {
                                int w_idx = (f * 300) + (ch * 25) + (kr * 5) + kc;
                                sum += conv2_w[w_idx];
                            }
                        }
                    }
                }
                output[f][r][c] = lif_node(sum, mem[f][r][c]);
            }
        }
    }
}

// --------------------------------------------------------
// Layer 2: Pool 8x8 -> 4x4
// --------------------------------------------------------
void layer2_pool(spike_t input[32][8][8], spike_t output[32][4][4]) {
    for(int ch=0; ch<32; ch++) {
        for(int r=0; r<4; r++) {
            for(int c=0; c<4; c++) {
                output[ch][r][c] = (input[ch][r*2][c*2] | input[ch][r*2+1][c*2] | 
                                    input[ch][r*2][c*2+1] | input[ch][r*2+1][c*2+1]);
            }
        }
    }
}


// --- NEW SYSTEM TOP LEVEL ---
// This replaces the complex Verilog state machine.
void hls_image_processor(
    hls::stream<data_t> &uart_stream, // Stream Input (connects to UART RX)
    ap_uint<4> *led_output            // Direct LED Output
) {
    #pragma HLS INTERFACE axis port=uart_stream
    #pragma HLS INTERFACE ap_none port=led_output
    #pragma HLS INTERFACE ap_ctrl_none port=return // Auto-start, never stops

    // Static SNN State
    static acc_t mem1[12][24][24]; 
    static acc_t mem2[32][8][8];   
    static acc_t mem3[10];
    
    // Internal Image Buffer
    spike_t input_spikes[1][28][28];
    // Partition to allow fast access
    #pragma HLS ARRAY_PARTITION variable=input_spikes cyclic factor=5 dim=3
    #pragma HLS ARRAY_PARTITION variable=input_spikes cyclic factor=5 dim=2

    // 1. RECEIVE PHASE (Blocking Read)
    // The HLS core will "pause" here until 784 bytes have arrived.
    // This replaces the Verilog RAM buffer logic!
    Load_Loop: for(int i=0; i<784; i++) {
        data_t incoming_pixel = uart_stream.read(); // Blocks until data exists
        input_spikes[0][i/28][i%28] = (incoming_pixel > 100) ? 1 : 0;
    }

    // 2. RESET PHASE
    Reset_L1: for(int i=0; i<12; i++) for(int j=0; j<24; j++) for(int k=0; k<24; k++) mem1[i][j][k] = 0;
    Reset_L2: for(int i=0; i<32; i++) for(int j=0; j<8; j++)  for(int k=0; k<8; k++)  mem2[i][j][k] = 0;
    Reset_L3: for(int i=0; i<10; i++) mem3[i] = 0;

    // 3. INFERENCE PHASE
    int spike_counts[10] = {0};
    
    // Local Buffers for layers
    spike_t l1_spikes[12][24][24];
    spike_t l1_pooled[12][12][12];
    spike_t l2_spikes[32][8][8];
    spike_t l2_pooled[32][4][4];

    Time_Loop: for (int t = 0; t < NUM_STEPS; t++) {
        // Layer 1
        layer1_conv_lif(input_spikes, l1_spikes, mem1);
        layer1_pool(l1_spikes, l1_pooled);

        // Layer 2
        layer2_conv_lif(l1_pooled, l2_spikes, mem2);
        layer2_pool(l2_spikes, l2_pooled);

        // FC Layer
        for (int n = 0; n < 10; n++) {
            acc_t sum = fc_b[n];
            int weight_idx = 0; 
            for(int c_ch = 0; c_ch < 32; c_ch++) {
                for(int h = 0; h < 4; h++) {
                    for(int w = 0; w < 4; w++) {
                        if(l2_pooled[c_ch][h][w]) {
                            sum += fc_w[n * 512 + weight_idx];
                        }
                        weight_idx++;
                    }
                }
            }
            if (lif_node(sum, mem3[n])) spike_counts[n]++;
        }
    }

    // 4. OUTPUT PHASE
    int max_val = -1;
    int winner = 0;
    for(int i=0; i<10; i++) {
        if (spike_counts[i] > max_val) {
            max_val = spike_counts[i];
            winner = i;
        }
    }
    
    // Write result to LEDs
    *led_output = (ap_uint<4>)winner;
}