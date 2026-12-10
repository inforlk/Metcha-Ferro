# Posiciones (mm) medidas en la foto (1050 px = 101,6 mm)
P = {
    "IN_L_INPUT": (6.63, 15.07), "IN_R_INPUT": (19.64, 15.10),
    "SOS_INPUT": (42.33, 17.03), "SOS_PARAM": (59.94, 17.56),
    "OUT_L_OUTPUT": (81.04, 15.12), "OUT_R_OUTPUT": (94.0, 15.10),
    "GENE_ATT_PARAM": (23.60, 34.88), "SLIDE_ATT_PARAM": (77.90, 34.98),
    "VARI_PARAM": (50.65, 44.37),
    "GENE_INPUT": (7.98, 44.22), "SLIDE_INPUT": (93.52, 44.17),
    "GENE_PARAM": (25.50, 57.20), "SLIDE_PARAM": (75.04, 57.14),
    "VARI_ATT_PARAM": (50.80, 67.60),
    "MORPH_INPUT": (7.74, 75.47), "MORPH_PARAM": (25.69, 81.72),
    "ORGANIZE_INPUT": (93.66, 75.91), "ORGANIZE_PARAM": (74.75, 81.43),
    "VARI_INPUT": (50.80, 85.83),
    "CLK_INPUT": (7.20, 91.90), "SHIFT_INPUT": (94.45, 91.30),
    "CV_OUTPUT": (20.0, 99.70), "EOSG_OUTPUT": (50.85, 99.50),
    "SHIFT_PARAM": (79.90, 103.90),
    "PLAY_INPUT": (7.05, 114.0), "REC_INPUT": (20.85, 113.60),
    "REC_PARAM": (35.27, 114.05), "SPLICE_PARAM": (51.30, 114.40),
    "SPLICE_INPUT": (66.30, 113.60),
}
BIG = ("VARI_PARAM", "GENE_PARAM", "SLIDE_PARAM", "MORPH_PARAM", "ORGANIZE_PARAM")
SMALL = ("SOS_PARAM", "GENE_ATT_PARAM", "SLIDE_ATT_PARAM", "VARI_ATT_PARAM")

# anillos impresos (centro, radios)
RINGS = {
    "CLK_INPUT": (5.65, 6.6), "SHIFT_INPUT": (5.65, 6.6), "REC_INPUT": (4.8, 5.65), "SPLICE_INPUT": (5.6, 6.55),
    "SHIFT_PARAM": (4.0,), "SPLICE_PARAM": (4.0,),
}
REEL = (35.35, 99.5, 5.0)          # aro blanco; la luz va dentro
CVBOX = {
    "SOS_INPUT": (35.41, 12.00, 49.25, 22.06),
    "GENE_INPUT": (0.29, 39.19, 15.68, 49.25),
    "SLIDE_INPUT": (86.12, 39.19, 100.92, 49.16),
    "MORPH_INPUT": (0.29, 70.35, 15.19, 80.60),
    "ORGANIZE_INPUT": (86.21, 70.93, 101.12, 80.89),
    "VARI_INPUT": (43.64, 80.80, 57.96, 90.86),
}

# marcas de cero de los atenuverters (se redibujan rectas): (x, y0, y1)
TICKS = [(50.85, 103.4, 105.15),
         (23.60, 34.88 - 8.1, 34.88 - 5.9), (77.90, 34.98 - 8.1, 34.98 - 5.9), (50.80, 67.60 - 8.1, 67.60 - 5.9),
         (49.83, 67.60 - 9.7, 67.60 - 5.35), (51.77, 67.60 - 9.7, 67.60 - 5.35)]
TICK_ERASE = [(50.2, 103.3, 51.5, 104.95), (22.4, 34.88 - 8.7, 24.8, 34.88 - 4.8), (76.7, 34.98 - 8.7, 79.1, 34.98 - 4.8), (49.25, 67.60 - 9.75, 52.35, 67.60 - 4.8)]
