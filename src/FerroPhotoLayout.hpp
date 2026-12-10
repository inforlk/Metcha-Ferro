// Generado por tools/make_photo_panel.py: no editar a mano.
#pragma once
#include <rack.hpp>

namespace ferro_photo {

static const rack::math::Vec IN_L_INPUT = rack::mm2px(rack::math::Vec(6.630f, 15.070f));
static const rack::math::Vec IN_R_INPUT = rack::mm2px(rack::math::Vec(19.640f, 15.100f));
static const rack::math::Vec SOS_INPUT = rack::mm2px(rack::math::Vec(42.330f, 17.030f));
static const rack::math::Vec SOS_PARAM = rack::mm2px(rack::math::Vec(59.940f, 17.560f));
static const rack::math::Vec OUT_L_OUTPUT = rack::mm2px(rack::math::Vec(81.040f, 15.120f));
static const rack::math::Vec OUT_R_OUTPUT = rack::mm2px(rack::math::Vec(94.000f, 15.100f));
static const rack::math::Vec GENE_ATT_PARAM = rack::mm2px(rack::math::Vec(23.600f, 34.880f));
static const rack::math::Vec SLIDE_ATT_PARAM = rack::mm2px(rack::math::Vec(77.900f, 34.980f));
static const rack::math::Vec VARI_PARAM = rack::mm2px(rack::math::Vec(50.650f, 44.370f));
static const rack::math::Vec GENE_INPUT = rack::mm2px(rack::math::Vec(7.980f, 44.220f));
static const rack::math::Vec SLIDE_INPUT = rack::mm2px(rack::math::Vec(93.520f, 44.170f));
static const rack::math::Vec GENE_PARAM = rack::mm2px(rack::math::Vec(25.500f, 57.200f));
static const rack::math::Vec SLIDE_PARAM = rack::mm2px(rack::math::Vec(75.040f, 57.140f));
static const rack::math::Vec VARI_ATT_PARAM = rack::mm2px(rack::math::Vec(50.800f, 67.600f));
static const rack::math::Vec MORPH_INPUT = rack::mm2px(rack::math::Vec(7.740f, 75.470f));
static const rack::math::Vec MORPH_PARAM = rack::mm2px(rack::math::Vec(25.690f, 81.720f));
static const rack::math::Vec ORGANIZE_INPUT = rack::mm2px(rack::math::Vec(93.660f, 75.910f));
static const rack::math::Vec ORGANIZE_PARAM = rack::mm2px(rack::math::Vec(74.750f, 81.430f));
static const rack::math::Vec VARI_INPUT = rack::mm2px(rack::math::Vec(50.800f, 85.830f));
static const rack::math::Vec CLK_INPUT = rack::mm2px(rack::math::Vec(7.200f, 91.900f));
static const rack::math::Vec SHIFT_INPUT = rack::mm2px(rack::math::Vec(94.450f, 91.300f));
static const rack::math::Vec CV_OUTPUT = rack::mm2px(rack::math::Vec(20.000f, 99.700f));
static const rack::math::Vec EOSG_OUTPUT = rack::mm2px(rack::math::Vec(50.850f, 99.500f));
static const rack::math::Vec SHIFT_PARAM = rack::mm2px(rack::math::Vec(79.900f, 103.900f));
static const rack::math::Vec PLAY_INPUT = rack::mm2px(rack::math::Vec(7.050f, 114.000f));
static const rack::math::Vec REC_INPUT = rack::mm2px(rack::math::Vec(20.850f, 113.600f));
static const rack::math::Vec REC_PARAM = rack::mm2px(rack::math::Vec(35.270f, 114.050f));
static const rack::math::Vec SPLICE_PARAM = rack::mm2px(rack::math::Vec(51.300f, 114.400f));
static const rack::math::Vec SPLICE_INPUT = rack::mm2px(rack::math::Vec(66.300f, 113.600f));
static const rack::math::Vec REEL_LIGHT = rack::mm2px(rack::math::Vec(35.35f, 99.5f));
static const float REEL_R = 4.35f;
static const float SPLICE_WIN[4] = {62.75f, 98.25f, 71.45f, 103.5f};
static const float BARS_X[2] = {2.0f, 13.2f};
static const float BARS_Y[10] = {100.01f, 100.97f, 101.49f, 102.52f, 103.01f, 104.07f, 104.49f, 105.59f, 106.07f, 107.04f};
static const float ARC_C[4] = {49.25f, 43.5f, 52.25f, 43.5f};
static const float ARC_RADII[6] = {8.95f, 10.95f, 12.1f, 13.1f, 14.35f, 15.45f};
static const float ARC_A[2] = {-58.0f, 34.0f};
// tramos de arco: lado (0 = izq), radio, t0, t1 (0 = arriba, 1 = abajo)
static const float ARC_SEGS[48] = {0.0000f, 8.9500f, 0.2475f, 1.0000f, 0.0000f, 10.9500f, 0.0000f, 0.8875f, 0.0000f, 12.1000f, 0.0000f, 1.0000f, 0.0000f, 13.1000f, 0.0000f, 1.0000f, 0.0000f, 14.3500f, 0.0000f, 1.0000f, 0.0000f, 15.4500f, 0.0000f, 1.0000f, 1.0000f, 8.9500f, 0.2475f, 1.0000f, 1.0000f, 10.9500f, 0.0000f, 0.8875f, 1.0000f, 12.1000f, 0.0000f, 1.0000f, 1.0000f, 13.1000f, 0.0000f, 1.0000f, 1.0000f, 14.3500f, 0.0000f, 1.0000f, 1.0000f, 15.4500f, 0.0000f, 1.0000f};
static const int ARC_SEGS_N = 12;
static const float ARC_W = 0.5f;

} // namespace ferro_photo
