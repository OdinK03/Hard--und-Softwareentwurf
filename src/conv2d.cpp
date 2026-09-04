//============================================================================
// conv2d.cpp — Grundgerüst: 3x3-Faltung mit Line-Buffer
//
// Vervollständigen Sie die mit TODO (B1) ... TODO (B5) markierten Stellen.
// Die Nummerierung entspricht den Teilaufgaben in der Aufgabenstellung.
//
// Architektur (siehe Aufgabenstellung, Abschnitt 2):
//   - AXI4-Stream Ein-/Ausgang (8-Bit-Graustufenpixel im 32-Bit-Datenwort
//   - Kernel-Koeffizienten + Normierungs-Shift über AXI4-Lite
//   - 2 Line-Buffer (BRAM) + 3x3-Fenster (Register)
//   - Ziel: II=1 im inneren Loop => 1 Pixel pro Takt
//
// Randbehandlung (vorgegeben, nicht ändern):
//   Die Loops laufen bis HEIGHT+1 bzw. WIDTH+1 ("extended loop"). Eingabe
//   nur solange row<HEIGHT && col<WIDTH, Ausgabe erst ab row>=1 && col>=1.
//   Damit gilt: #Ausgabepixel == #Eingabepixel (wichtig für den DMA!).
//   Das Ausgabepixel bei (row,col) entspricht der Bildposition (row-1,col-1).
//============================================================================

#include <hls_stream.h>
#include <ap_axi_sdata.h>
#include <ap_int.h>

#define WIDTH   640
#define HEIGHT  480

typedef ap_axis<32, 0, 0, 0>  axis_t;   // TDATA=32 Bit, mit TLAST/TKEEP/TSTRB
typedef ap_uint<8>            pixel_t;  // Graustufenpixel 0..255
typedef ap_int<8>             coef_t;   // Koeffizienten -128..127
typedef ap_int<20>            acc_t;    // Akkumulator — Breite in A2 begründen!

void conv2d(hls::stream<axis_t> &in_stream,
            hls::stream<axis_t> &out_stream,
            coef_t   kernel[9],      // zeilenweise: kernel[0..2] = oberste Zeile
            ap_uint<4> shift)        // Normierung: Ergebnis >>= shift
{
    // AXI-Interfaces sind vorgegeben — Wirkung in der Doku erläutern (Teil B)
    #pragma HLS INTERFACE axis      port=in_stream
    #pragma HLS INTERFACE axis      port=out_stream
    #pragma HLS INTERFACE s_axilite port=kernel  bundle=ctrl
    #pragma HLS INTERFACE s_axilite port=shift   bundle=ctrl
    #pragma HLS INTERFACE s_axilite port=return  bundle=ctrl

    // Zwei Bildzeilen im BRAM:
    //   line_buf[0][c] enthält das Pixel der Zeile row-2 an Spalte c
    //   line_buf[1][c] enthält das Pixel der Zeile row-1 an Spalte c
    static pixel_t line_buf[2][WIDTH];
    // TODO (B5): Pragma ergänzen, damit beide Zeilen im selben Takt
    //            gelesen werden können. Begründung in der Doku (Teil D2)!
    #pragma HLS ARRAY_PARTITION variable=line_buf  type=complete  dim=1
    // 3x3-Fenster: window[i][j], i = Zeile (0=oben), j = Spalte (0=links)
    pixel_t window[3][3];
    // TODO (B5): Pragma ergänzen, damit alle 9 Werte parallel in Registern
    //            verfügbar sind.
    #pragma HLS ARRAY_PARTITION variable=window  type=complete  dim=0
    //#pragma HLS BIND_STORAGE variable=line_buf type=RAM_1P impl=BRAM      // Pragma zum Umgehen der automatischen Optimierungsverfahren
    // Lokale Kopie der Koeffizienten (vermeidet AXI-Lite-Zugriffe im Loop)
    coef_t k[9];
    #pragma HLS ARRAY_PARTITION variable=k complete
    for (int i = 0; i < 9; i++)
        k[i] = kernel[i];

    RowLoop:
    for (int row = 0; row < HEIGHT + 1; row++) {
        ColLoop:
        for (int col = 0; col < WIDTH + 1; col++) {
            // TODO (B5): Pipeline-Pragma mit Ziel-II ergänzen.
            #pragma HLS pipeline II=1
            //----------------------------------------------------------------
            // 1) Neues Pixel lesen (vorgegeben)
            //----------------------------------------------------------------
            pixel_t new_pix = 0;
            if (row < HEIGHT && col < WIDTH) {
                axis_t in_val = in_stream.read();
                new_pix = in_val.data.range(7, 0);
            }

            //----------------------------------------------------------------
            // 2) TODO (B1): Fenster um eine Spalte nach links schieben.
            //    Nach diesem Schritt sind window[i][2] "frei" für die neue
            //    rechte Spalte.
            //----------------------------------------------------------------

            for (int i = 0; i < 3; i++) {
                for (int j = 0; j < 2; j++) {
                    window[i][j] = window[i][j+1];
                }
            }

            //----------------------------------------------------------------
            // 3) TODO (B2): Rechte Fensterspalte laden und Line-Buffer
            //    aktualisieren.
            //    Fall col < WIDTH:
            //      - window[0][2], window[1][2] aus den Line-Buffern,
            //        window[2][2] = new_pix
            //      - danach Line-Buffer "nach oben" schieben und new_pix
            //        in line_buf[1][col] ablegen
            //    Fall col == WIDTH (rechter Bildrand):
            //      - rechte Fensterspalte mit 0 füllen (Zero-Padding)
            //    Achtung: Auf die Reihenfolge von Lesen und Schreiben achten!
            //----------------------------------------------------------------

            if (col < WIDTH) {
           
                for (int i = 0; i < 3; i++) {
                    if (i == 2) {
                        window[i][2] = new_pix;
                    }
                    else {
                        window[i][2] = line_buf[i][col];    
                    }
                } 
                line_buf[0][col] = line_buf[1][col];
                line_buf[1][col] = new_pix;
            }

            else {                                          // else statt else if reicht hier, da col nur Werte zwischen 0 und WIDTH annimmt, somit erfüllt nur col == WIDTH nicht die Bedingung col < WIDTH
                for (int i = 0; i < 3; i++) {
                        window[i][2] = 0;
                }
            }               
   
            //----------------------------------------------------------------
            // 4) TODO (B3) + TODO (B4): Berechnung und Ausgabe,
            //    nur wenn row >= 1 && col >= 1.
            //    - MAC über alle 9 Fensterwerte mit k[3*i + j]
            //    - Normierung: acc >>= shift  (arithmetischer Shift!)
            //    - Sättigung auf [0, 255]  (warum? -> Teil A3)
            //    - axis_t befüllen: data, keep = -1, strb = -1
            //    - TLAST genau am letzten Ausgabepixel setzen (B4)
            //----------------------------------------------------------------
            if (row >= 1 && col >= 1) {
                acc_t acc = 0;
                for (int i = 0; i < 3; i++) {
                    for (int j = 0; j < 3; j++) {
                        acc += window[i][j] * k[3*i + j];
                    }
                }

                acc >>= shift;
                pixel_t out_pix;
                
                if (acc < 0) {
                    out_pix = 0;
                } 

                else if (acc > 255) {
                    out_pix = 255;
                }

                else {
                    out_pix = acc;
                }

                axis_t out_val;
                out_val.data = (ap_uint<32>)out_pix;
                out_val.keep = -1;
                out_val.strb = -1;
                out_val.last = (row == HEIGHT && col == WIDTH);         // B4
                out_stream.write(out_val);
            }
        }
    }
}
