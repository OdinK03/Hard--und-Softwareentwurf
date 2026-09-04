//============================================================================
// conv2d_sobel.cpp — Erweiterung: Sobel-Betrag |Gx| + |Gy| in 1 Durchlauf
//============================================================================

#include "conv2d_sobel.h"

void conv2d_sobel(
    hls::stream<axis_t> &in_stream,
    hls::stream<axis_t> &out_stream,
    coef_t  kernel_x[9],
    coef_t  kernel_y[9],
    ap_uint<4> shift)
{
    // AXI4-Interfaces
    #pragma HLS INTERFACE axis      port=in_stream
    #pragma HLS INTERFACE axis      port=out_stream
    #pragma HLS INTERFACE s_axilite port=kernel_x bundle=ctrl
    #pragma HLS INTERFACE s_axilite port=kernel_y bundle=ctrl
    #pragma HLS INTERFACE s_axilite port=shift    bundle=ctrl
    #pragma HLS INTERFACE s_axilite port=return   bundle=ctrl

    // Speicherelemente
    static pixel_t line_buf[2][WIDTH];
    #pragma HLS ARRAY_PARTITION variable=line_buf type=complete dim=1

    pixel_t window[3][3];
    #pragma HLS ARRAY_PARTITION variable=window type=complete dim=0

    // Lokale Kopien für BEIDE Koeffizientensätze in Registern auflösen
    coef_t k_x[9];
    #pragma HLS ARRAY_PARTITION variable=k_x complete
    coef_t k_y[9];
    #pragma HLS ARRAY_PARTITION variable=k_y complete

    for (int i = 0; i < 9; i++) {
        #pragma HLS PIPELINE
        k_x[i] = kernel_x[i];
        k_y[i] = kernel_y[i];
    }

    RowLoop:
    for (int row = 0; row < HEIGHT + 1; row++) {
        ColLoop:
        for (int col = 0; col < WIDTH + 1; col++) {
            #pragma HLS pipeline II=1

            // 1) Neues Pixel einlesen
            pixel_t new_pix = 0;
            if (row < HEIGHT && col < WIDTH) {
                axis_t in_val = in_stream.read();
                new_pix = in_val.data.range(7, 0);
            }

            // 2) Fenster nach links schieben
            for (int i = 0; i < 3; i++) {
                for (int j = 0; j < 2; j++) {
                    window[i][j] = window[i][j+1];
                }
            }

            // 3) Rechte Fensterspalte & Line-Buffer aktualisieren
            if (col < WIDTH) {
                for (int i = 0; i < 3; i++) {
                    if (i == 2) {
                        window[i][2] = new_pix;
                    } else {
                        window[i][2] = line_buf[i][col];
                    }
                }
                line_buf[0][col] = line_buf[1][col];
                line_buf[1][col] = new_pix;
            } else {
                for (int i = 0; i < 3; i++) {
                    window[i][2] = 0;
                }
            }

            // 4) Duale MAC-Berechnung, Normierung, Betragssumme und Sättigung
            if (row >= 1 && col >= 1) {
                acc_t acc_x = 0;
                acc_t acc_y = 0;

                // Parallele Akkumulation für Gx und Gy
                for (int i = 0; i < 3; i++) {
                    for (int j = 0; j < 3; j++) {
                        acc_x += window[i][j] * k_x[3*i + j];
                        acc_y += window[i][j] * k_y[3*i + j];
                    }
                }

                // Arithmetischer Shift zur Normierung
                acc_x >>= shift;
                acc_y >>= shift;

                // Betragsbildung: |Gx| und |Gy|
                acc_t abs_x = (acc_x < 0) ? (acc_t)(-acc_x) : acc_x;
                acc_t abs_y = (acc_y < 0) ? (acc_t)(-acc_y) : acc_y;

                // Sobel-Betrag: |Gx| + |Gy|
                acc_t total_acc = abs_x + abs_y;

                // Sättigung auf [0, 255]
                pixel_t out_pix;
                if (total_acc > 255) {
                    out_pix = 255;
                } else {
                    out_pix = (pixel_t)total_acc;
                }

                // AXI-Stream Ausgang Befüllen
                axis_t out_val;
                out_val.data = (ap_uint<32>)out_pix;
                out_val.keep = -1;
                out_val.strb = -1;
                out_val.last = (row == HEIGHT && col == WIDTH);
                out_stream.write(out_val);
            }
        }
    }
}
