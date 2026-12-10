/*
 * tb_conv3x3_relu.cpp - C simulation testbench for conv3x3_relu.
 *
 * 1. Randomised tests: random images, kernels, shift and bias across
 *    corner-case sizes (1-row images, 4-pixel-wide images, max width).
 *    Every output is compared with the C reference (common/conv_ref.c),
 *    and the TLAST position and beat count are checked.
 * 2. MRI pipeline: runs data/mri_slice.pgm through the two-pass pipeline
 *    (Gaussian denoise -> Laplacian edges) and compares against both the C
 *    reference and the NumPy golden files from python/mri_phantom.py.
 *    Outputs are written to data/hls_pass1.pgm and data/hls_pass2.pgm.
 *
 * Works in Vitis HLS csim and with plain g++ (scripts/run_csim.sh).
 * Returns 0 on success, as Vitis HLS expects.
 */
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include "conv3x3_relu.h"
#include "../common/conv_ref.h"

#ifndef DATA_DIR
#define DATA_DIR "../data"
#endif

static int run_hw(const std::vector<uint8_t> &in, std::vector<uint8_t> &out,
                  int w, int h, const conv_params_t &p)
{
    hls::stream<axis_t> s_in, s_out;
    const int wpr = w / 4;
    for (int i = 0; i < w * h; i += 4) {
        axis_t b;
        b.data = (uint32_t)in[i] | ((uint32_t)in[i + 1] << 8) |
                 ((uint32_t)in[i + 2] << 16) | ((uint32_t)in[i + 3] << 24);
        b.keep = 0xF; b.strb = 0xF;
        b.last = (i + 4 == w * h);
        s_in.write(b);
    }
    uint32_t k0123, k4567, k8s;
    conv_pack_params(&p, &k0123, &k4567, &k8s);
    conv3x3_relu(s_in, s_out, w, h, k0123, k4567, k8s, p.bias);

    int errors = 0;
    if (!s_in.empty()) { printf("  ERROR: input stream not fully consumed\n"); errors++; }
    if ((int)s_out.size() != wpr * h) {
        printf("  ERROR: %d output beats, expected %d\n", (int)s_out.size(), wpr * h);
        return errors + 1;
    }
    out.assign(w * h, 0);
    for (int i = 0; i < wpr * h; i++) {
        axis_t b = s_out.read();
        const bool want_last = (i == wpr * h - 1);
        if ((bool)b.last != want_last) { printf("  ERROR: TLAST wrong at beat %d\n", i); errors++; }
        const uint32_t d = (uint32_t)b.data;
        for (int l = 0; l < 4; l++) out[i * 4 + l] = (uint8_t)(d >> (8 * l));
    }
    return errors;
}

static int compare(const std::vector<uint8_t> &a, const std::vector<uint8_t> &b,
                   int w, const char *what)
{
    int bad = 0;
    for (size_t i = 0; i < a.size(); i++) {
        if (a[i] != b[i]) {
            if (bad < 5) printf("  MISMATCH %s at (%d,%d): %d vs %d\n", what,
                                (int)(i / w), (int)(i % w), a[i], b[i]);
            bad++;
        }
    }
    return bad;
}

static bool read_pgm(const char *path, std::vector<uint8_t> &img, int &w, int &h)
{
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    int maxv;
    if (fscanf(f, "P5 %d %d %d", &w, &h, &maxv) != 3) { fclose(f); return false; }
    fgetc(f);
    img.resize(w * h);
    size_t n = fread(img.data(), 1, img.size(), f);
    fclose(f);
    return n == img.size();
}

static void write_pgm(const char *path, const std::vector<uint8_t> &img, int w, int h)
{
    FILE *f = fopen(path, "wb");
    if (!f) return;
    fprintf(f, "P5\n%d %d\n255\n", w, h);
    fwrite(img.data(), 1, img.size(), f);
    fclose(f);
}

int main()
{
    int fails = 0, tests = 0;
    srand(2026);

    /* ---- 1. randomised tests ------------------------------------------ */
    const int sizes[][2] = {{4, 1}, {4, 2}, {4, 3}, {8, 1}, {8, 8}, {12, 5},
                            {16, 16}, {64, 3}, {128, 128}, {256, 2}, {256, 64}};
    for (auto &s : sizes) {
        for (int rep = 0; rep < 4; rep++) {
            const int w = s[0], h = s[1];
            std::vector<uint8_t> in(w * h), hw, ref(w * h);
            for (auto &v : in) v = rand() & 0xFF;
            conv_params_t p;
            for (int i = 0; i < 9; i++) p.k[i] = (int8_t)((rand() % 33) - 16);
            if (rep == 0) for (int i = 0; i < 9; i++) p.k[i] = (i == 4) ? 127 : -128;
            p.shift = rand() % 8;
            p.bias = (rand() % 2001) - 1000;
            conv3x3_relu_ref(in.data(), ref.data(), w, h, &p);
            int e = run_hw(in, hw, w, h, p);
            e += compare(hw, ref, w, "random");
            tests++;
            if (e) { fails++; printf("FAIL random %dx%d rep %d\n", w, h, rep); }
        }
    }
    printf("[csim] randomised: %d/%d tests passed\n", tests - fails, tests);

    /* ---- 2. MRI two-pass pipeline ------------------------------------- */
    std::vector<uint8_t> slice, g1, g2;
    int w, h, gw, gh;
    if (!read_pgm(DATA_DIR "/mri_slice.pgm", slice, w, h)) {
        printf("[csim] %s/mri_slice.pgm not found - run python/mri_phantom.py first\n", DATA_DIR);
        return 1;
    }
    const conv_params_t gauss   = {{1, 2, 1, 2, 4, 2, 1, 2, 1}, 4, 0};
    const conv_params_t laplace = {{-1, -1, -1, -1, 8, -1, -1, -1, -1}, 0, 0};

    std::vector<uint8_t> hw1, hw2, ref1(w * h), ref2(w * h);
    int e = run_hw(slice, hw1, w, h, gauss);
    e += run_hw(hw1, hw2, w, h, laplace);
    conv3x3_relu_ref(slice.data(), ref1.data(), w, h, &gauss);
    conv3x3_relu_ref(ref1.data(), ref2.data(), w, h, &laplace);
    e += compare(hw1, ref1, w, "pass1 vs C ref");
    e += compare(hw2, ref2, w, "pass2 vs C ref");
    if (read_pgm(DATA_DIR "/golden_pass1.pgm", g1, gw, gh) &&
        read_pgm(DATA_DIR "/golden_pass2.pgm", g2, gw, gh)) {
        e += compare(hw1, g1, w, "pass1 vs NumPy");
        e += compare(hw2, g2, w, "pass2 vs NumPy");
    } else {
        printf("[csim] NumPy golden files missing\n"); e++;
    }
    write_pgm(DATA_DIR "/hls_pass1.pgm", hw1, w, h);
    write_pgm(DATA_DIR "/hls_pass2.pgm", hw2, w, h);
    int edges = 0;
    for (auto v : hw2) edges += (v > 32);
    printf("[csim] MRI %dx%d two-pass pipeline: %s (edge pixels > 32: %d)\n",
           w, h, e ? "FAIL" : "bit-exact vs C reference and NumPy", edges);
    if (e) fails++;

    printf(fails ? "[csim] *** FAILED ***\n" : "[csim] ALL TESTS PASSED\n");
    return fails ? 1 : 0;
}
