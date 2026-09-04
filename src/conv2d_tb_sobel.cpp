//============================================================================
// tb_conv2d_sobel.cpp — Testbench für den Sobel-Betrags-Kernel
//============================================================================

#include <iostream>
#include <iomanip>
#include <cmath>
#include "conv2d_sobel.h"

int main() {
    hls::stream<axis_t> in_stream("in_stream");
    hls::stream<axis_t> out_stream("out_stream");

    // 1. Definition der Sobel-Koeffizienten (3x3 zeilenweise)
    // Gx: Erkennt vertikale Kanten (Änderung in x-Richtung)
    coef_t kernel_x[9] = {
        -1,  0,  1,
        -2,  0,  2,
        -1,  0,  1
    };

    // Gy: Erkennt horizontale Kanten (Änderung in y-Richtung)
    coef_t kernel_y[9] = {
        -1, -2, -1,
         0,  0,  0,
         1,  2,  1
    };

    // Normierungs-Shift: Sobel-Summe (1+2+1=4) -> shift=3 entspricht Teilen durch 8 (oder shift=2 je nach Normierung)
    // Bei Standard-Sobel wird meist shift=2 oder shift=3 genutzt. Wir nutzen hier shift=2.
    ap_uint<4> shift = 2;

    std::cout << "--- Start C-Simulation: Sobel 2D ---" << std::endl;

    // 2. Eingabebild erzeugen & in den AXI-Stream schreiben
    // Wir erzeugen eine vertikale Kante in der Mitte des Bildes (Spalte 320)
    std::cout << "Generiere Testbild (" << WIDTH << "x" << HEIGHT << ")..." << std::endl;
    for (int r = 0; r < HEIGHT; r++) {
        for (int c = 0; c < WIDTH; c++) {
            axis_t in_val;
            
            // Linke Hälfte schwarz (0), rechte Hälfte weiß (255)
            pixel_t pix = (c < WIDTH / 2) ? 0 : 255;
            
            in_val.data = (ap_uint<32>)pix;
            in_val.keep = -1;
            in_val.strb = -1;
            in_val.last = (r == HEIGHT - 1 && c == WIDTH - 1);

            in_stream.write(in_val);
        }
    }

    // 3. Aufruf der HLS Top-Funktion
    std::cout << "Führe conv2d_sobel aus..." << std::endl;
    conv2d_sobel(in_stream, out_stream, kernel_x, kernel_y, shift);

    // 4. Ausgabestrom prüfen & auslesen
    int out_count = 0;
    bool last_found = false;
    bool error = false;

    // Speicher für einen kleinen Ausgabeausschnitt zur Anzeige auf der Konsole
    pixel_t preview[HEIGHT][WIDTH];

    while (!out_stream.empty()) {
        axis_t out_val = out_stream.read();
        pixel_t pix = (pixel_t)out_val.data.range(7, 0);

        int r = out_count / WIDTH;
        int c = out_count % WIDTH;

        if (r < HEIGHT && c < WIDTH) {
            preview[r][c] = pix;
        }

        // TLAST-Prüfung: Darf nur beim allerletzten Pixel gesetzt sein
        if (out_val.last) {
            if (out_count == (WIDTH * HEIGHT) - 1) {
                last_found = true;
            } else {
                std::cout << "FEHLER: TLAST zu früh gesetzt bei Pixel " << out_count << "!" << std::endl;
                error = true;
            }
        }

        out_count++;
    }

    // 5. Validierung der Ergebnisse
    std::cout << "Anzahl Ausgabepixel: " << out_count << " (Soll: " << (WIDTH * HEIGHT) << ")" << std::endl;

    if (out_count != WIDTH * HEIGHT) {
        std::cout << "FEHLER: Falsche Anzahl an Ausgabepixeln!" << std::endl;
        error = true;
    }

    if (!last_found) {
        std::cout << "FEHLER: TLAST wurde am Bildende nicht gesetzt!" << std::endl;
        error = true;
    }

    // 6. Konsolenausgabe eines Zeilenausschnitts rund um die Kante
    std::cout << "\nErgebnis-Vorschau Zeile 10 (Spalten 315 bis 325):" << std::endl;
    std::cout << "Spalte: ";
    for (int c = 315; c <= 325; c++) std::cout << std::setw(5) << c;
    std::cout << "\nWert:   ";
    for (int c = 315; c <= 325; c++) std::cout << std::setw(5) << (int)preview[10][c];
    std::cout << std::endl;

    // Erklärung der Konsolenausgabe:
    // Vor Spalte 320: 0 (flaches Schwarz)
    // An Spalte 320: Hoher Wert / 255 (Kante erkannt durch Gx)
    // Nach Spalte 320: 0 (flaches Weiß)

    if (!error) {
        std::cout << "\n>>> SIMULATION ERFOLGREICH BESTANDEN <<<" << std::endl;
        return 0;
    } else {
        std::cout << "\n>>> SIMULATION FEHLGESCHLAGEN <<<" << std::endl;
        return 1;
    }
}
