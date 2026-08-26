//============================================================================
//
// conv2d_tb.cpp — Testbench mit Software-Referenzmodell
//
//============================================================================

#include <cstdio>
#include <cstdlib>
#include <hls_stream.h>
#include <ap_axi_sdata.h>
#include <ap_int.h>

#define WIDTH   640
#define HEIGHT  480

typedef ap_axis<32, 0, 0, 0> axis_t;
typedef ap_uint<8>           pixel_t;
typedef ap_int<8>            coef_t;

void conv2d(hls::stream<axis_t> &in_stream,
            hls::stream<axis_t> &out_stream,
            coef_t kernel[9], ap_uint<4> shift);

//----------------------------------------------------------------------------
// Software-Referenz mit Zero-Padding
//----------------------------------------------------------------------------
static void conv2d_ref(const unsigned char *img, unsigned char *out,
                       const int k[9], int shift)
{
    for (int r = 0; r < HEIGHT; r++) {
        for (int c = 0; c < WIDTH; c++) {
            int acc = 0;
            for (int i = -1; i <= 1; i++)
                for (int j = -1; j <= 1; j++) {
                    int rr = r + i, cc = c + j;
                    int pix = (rr >= 0 && rr < HEIGHT && cc >= 0 && cc < WIDTH)
                              ? img[rr * WIDTH + cc] : 0;
                    acc += pix * k[(i + 1) * 3 + (j + 1)];
                }
            acc >>= shift;
            out[r * WIDTH + c] = (acc < 0) ? 0 : (acc > 255 ? 255 : acc);
        }
    }
}

//----------------------------------------------------------------------------
// Ein Testdurchlauf: DUT gegen Referenz, Ränder ausgenommen
//----------------------------------------------------------------------------
static int run_test(const char *name, const unsigned char *img,
                    const int k_int[9], int shift_int)
{
    static unsigned char ref[HEIGHT * WIDTH];
    conv2d_ref(img, ref, k_int, shift_int);

    coef_t k_hw[9];
    for (int i = 0; i < 9; i++) k_hw[i] = k_int[i];
    ap_uint<4> shift = shift_int;

    hls::stream<axis_t> in_stream, out_stream;
    for (int i = 0; i < HEIGHT * WIDTH; i++) {
        axis_t v;
        v.data = img[i];
        v.keep = -1; v.strb = -1;
        v.last = (i == HEIGHT * WIDTH - 1);
        in_stream.write(v);
    }

    conv2d(in_stream, out_stream, k_hw, shift);

    int errors = 0;
    bool tlast_ok = false;
    for (int r = 0; r < HEIGHT; r++) {
        for (int c = 0; c < WIDTH; c++) {
            if (out_stream.empty()) {
                printf("[%s] Fehler: zu wenige Ausgabepixel!\n", name);
                return ++errors;
            }
            axis_t v = out_stream.read();
            unsigned char hw = (unsigned char)(v.data.range(7, 0));
            bool border = (r == 0 || c == 0 || r == HEIGHT-1 || c == WIDTH-1);
            if (!border && hw != ref[r * WIDTH + c]) {
                if (errors < 5)
                    printf("[%s] Abweichung bei (%d,%d): HW=%d REF=%d\n",
                           name, r, c, hw, ref[r * WIDTH + c]);
                errors++;
            }
            if (r == HEIGHT-1 && c == WIDTH-1)
                tlast_ok = (v.last != 0);
        }
    }
    if (!out_stream.empty()) {
        printf("[%s] Fehler: zu viele Ausgabepixel!\n", name);
        errors++;
    }
    if (!tlast_ok) {
        printf("[%s] Fehler: TLAST am letzten Pixel nicht gesetzt!\n", name);
        errors++;
    }

    printf("[%s] %s (%d Abweichungen)\n", name,
           errors == 0 ? "PASSED" : "FAILED", errors);
    return errors;
}

//----------------------------------------------------------------------------
int main()
{
    static unsigned char img[HEIGHT * WIDTH];

    // Testbild: Rampe links, homogene Fläche rechts => vertikale Kante
    for (int r = 0; r < HEIGHT; r++)
        for (int c = 0; c < WIDTH; c++)
            img[r * WIDTH + c] = (c < WIDTH / 2) ? ((r + c) % 64) : 200;

    const int k_gauss[9]   = {1, 2, 1, 2, 4, 2, 1, 2, 1};   // shift 4
    const int k_sharpen[9] = {0,-1, 0,-1, 5,-1, 0,-1, 0};   // shift 0
    const int k_laplace[9] = {0,-1, 0,-1, 4,-1, 0,-1, 0};   // shift 0

    int total = 0;
    total += run_test("Gauss-Blur", img, k_gauss,   4);
    total += run_test("Sharpen",    img, k_sharpen, 0);
    total += run_test("Laplace",    img, k_laplace, 0);

    //------------------------------------------------------------------------
    // TODO (C2): Eigenen Testfall ergänzen, z.B. Dirac-Impuls:
    //   - Bild komplett 0, ein Pixel in der Bildmitte auf 255
    //   - Erwartung: Ausgabe = Kernel-Koeffizienten * 255 >> shift
    //     an den 9 Positionen um die Bildmitte (mit Sättigung!)
    //------------------------------------------------------------------------

    static unsigned char img_dirac[HEIGHT * WIDTH];   // automatisch komplett 0
    img_dirac[(HEIGHT/2) * WIDTH + (WIDTH/2)] = 255;

    const int k_dirac[9]   = {7, 2, 1, 9, 5, 2, 8, 3, 6};   // shift 4, vermeidet Sättigung bei allen Koeffizienten
    
    total += run_test("Dirac", img_dirac, k_dirac, 4);
    
    if (total == 0) {
        printf("\nAlle Tests PASSED.\n");
        return 0;
    }
    printf("\n%d Fehler insgesamt — Tests FAILED.\n", total);
    return 1;
}
