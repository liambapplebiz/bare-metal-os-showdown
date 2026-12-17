#include "../apps.h"
#include "../wm.h"
#include "../gfx.h"
#include "../audio.h"
#include "../string.h"

/* Integer sin/cos lookup table: angle 0..255 -> -256..256 */
static const int16_t g_s256[64] = {
      0,   6,  13,  19,  25,  31,  38,  44,
     50,  56,  62,  68,  74,  80,  86,  92,
     98, 104, 109, 115, 121, 126, 132, 137,
    142, 147, 152, 157, 162, 167, 172, 177,
    181, 185, 190, 194, 198, 202, 206, 209,
    213, 216, 220, 223, 226, 229, 231, 234,
    237, 239, 241, 243, 245, 247, 248, 250,
    251, 252, 253, 254, 255, 255, 256, 256
};

static int32_t fsin(int32_t a) {
    a &= 255;
    if (a < 64) return g_s256[a];
    if (a < 128) return g_s256[127 - a];
    if (a < 192) return -g_s256[a - 128];
    return -g_s256[255 - a];
}
static int32_t fcos(int32_t a) { return fsin(a + 64); }

typedef struct { int32_t x, y, z; } Vec3;

typedef struct {
    int32_t rx, ry, rz; /* Fixed-point angle (<< 4) */
    int32_t model;      /* 0=Cube, 1=Octahedron, 2=Torus */
    bool    auto_spin;
    bool    shaded;
    bool    dragging;
    int32_t last_mx, last_my;
} Studio3DState;

static Studio3DState g_3d;

/* Cube geometry */
static const Vec3 g_cube_v[8] = {
    {-110,-110,-110}, { 110,-110,-110}, { 110, 110,-110}, {-110, 110,-110},
    {-110,-110, 110}, { 110,-110, 110}, { 110, 110, 110}, {-110, 110, 110}
};
static const uint8_t g_cube_e[12][2] = {
    {0,1},{1,2},{2,3},{3,0},{4,5},{5,6},{6,7},{7,4},{0,4},{1,5},{2,6},{3,7}
};
static const uint8_t g_cube_f[6][4] = {
    {0,1,2,3}, {4,5,6,7}, {0,1,5,4}, {2,3,7,6}, {1,2,6,5}, {0,3,7,4}
};

/* Octahedron geometry */
static const Vec3 g_oct_v[6] = {
    {0, -155, 0}, {0, 155, 0}, {-135, 0, 0}, {135, 0, 0}, {0, 0, -135}, {0, 0, 135}
};
static const uint8_t g_oct_e[12][2] = {
    {0,2},{0,3},{0,4},{0,5}, {1,2},{1,3},{1,4},{1,5}, {2,4},{4,3},{3,5},{5,2}
};
static const uint8_t g_oct_f[8][3] = {
    {0,2,4},{0,4,3},{0,3,5},{0,5,2}, {1,4,2},{1,3,4},{1,5,3},{1,2,5}
};

static void project_vec(Vec3 v, int32_t rx, int32_t ry, int32_t rz,
                        int32_t cx, int32_t cy, int32_t* sx, int32_t* sy, int32_t* out_z) {
    /* Rotate Y */
    int32_t cy_ = fcos(ry), sy_ = fsin(ry);
    int32_t x1 = (v.x * cy_ + v.z * sy_) >> 8;
    int32_t z1 = (-v.x * sy_ + v.z * cy_) >> 8;
    int32_t y1 = v.y;

    /* Rotate X */
    int32_t cx_ = fcos(rx), sx_ = fsin(rx);
    int32_t y2 = (y1 * cx_ - z1 * sx_) >> 8;
    int32_t z2 = (y1 * sx_ + z1 * cx_) >> 8;
    int32_t x2 = x1;

    /* Rotate Z */
    int32_t cz_ = fcos(rz), sz_ = fsin(rz);
    int32_t x3 = (x2 * cz_ - y2 * sz_) >> 8;
    int32_t y3 = (x2 * sz_ + y2 * cz_) >> 8;
    int32_t z3 = z2;

    int32_t dist = 420;
    int32_t denom = dist + z3;
    if (denom < 80) denom = 80;
    *sx = cx + (x3 * 310) / denom;
    *sy = cy + (y3 * 310) / denom;
    *out_z = z3;
}

static void render_torus(int32_t vcx, int32_t vcy, int32_t rx, int32_t ry, int32_t rz) {
    const int R_SEG = 14;
    const int T_SEG = 8;
    int32_t px[14][8], py[14][8], pz[14][8];

    for (int i = 0; i < R_SEG; i++) {
        int32_t u = (i * 256) / R_SEG;
        int32_t cu = fcos(u), su = fsin(u);
        for (int j = 0; j < T_SEG; j++) {
            int32_t v = (j * 256) / T_SEG;
            int32_t cv = fcos(v), sv = fsin(v);
            int32_t ring = 96 + (42 * cv) / 256;
            Vec3 p;
            p.x = (ring * cu) / 256;
            p.y = (42 * sv) / 256;
            p.z = (ring * su) / 256;
            project_vec(p, rx, ry, rz, vcx, vcy, &px[i][j], &py[i][j], &pz[i][j]);
        }
    }

    for (int i = 0; i < R_SEG; i++) {
        int ni = (i + 1) % R_SEG;
        for (int j = 0; j < T_SEG; j++) {
            int nj = (j + 1) % T_SEG;
            uint32_t col = gfx_lerp_color(rgb(0, 245, 255), rgb(255, 55, 195), (uint32_t)i, R_SEG);
            if (g_3d.shaded && pz[i][j] < 35) {
                gfx_fill_triangle_alpha(px[i][j], py[i][j], px[ni][j], py[ni][j],
                                        px[ni][nj], py[ni][nj], col, 36);
            }
            gfx_draw_line(px[i][j], py[i][j], px[ni][j], py[ni][j], col);
            gfx_draw_line(px[i][j], py[i][j], px[i][nj], py[i][nj], rgb(120, 155, 255));
        }
    }
}

static void studio3d_render(Window* win, int32_t cx, int32_t cy, int32_t cw, int32_t ch) {
    (void)win;
    /* Toolbar background */
    gfx_fill_rect(cx, cy, cw, 34, rgb(14, 22, 46));
    gfx_fill_rect(cx, cy + 33, cw, 1, rgb(36, 62, 108));

    const char* btns[5] = { "Cube", "Octa", "Torus", "Shade", "Spin" };
    int32_t bx = cx + 8;
    for (int i = 0; i < 5; i++) {
        int32_t bw = (i < 3) ? 58 : 64;
        bool active = (i < 3) ? (g_3d.model == i)
                    : (i == 3 ? g_3d.shaded : g_3d.auto_spin);
        uint32_t bg = active ? rgb(22, 95, 140) : rgb(22, 32, 62);
        uint32_t br = active ? rgb(0, 245, 255) : rgb(52, 78, 124);
        gfx_fill_rounded_rect(bx, cy + 6, bw, 22, 5, bg);
        gfx_draw_rounded_rect(bx, cy + 6, bw, 22, 5, br);
        gfx_draw_text(bx + (bw - gfx_text_width(btns[i])) / 2, cy + 9,
                      btns[i], active ? rgb(245, 255, 255) : rgb(175, 200, 230));
        bx += bw + 6;
    }

    /* 3D Viewport */
    int32_t vy = cy + 34;
    int32_t vh = ch - 34;
    gfx_fill_gradient_v(cx, vy, cw, vh, rgb(6, 10, 24), rgb(14, 14, 38));

    /* Subtle floor grid lines inside viewport */
    for (int i = 1; i < 6; i++) {
        gfx_fill_rect_alpha(cx, vy + vh - i * 18, cw, 1, rgb(0, 180, 255), 24);
    }

    int32_t vcx = cx + cw / 2;
    int32_t vcy = vy + vh / 2 - 4;
    int32_t rx = (g_3d.rx >> 4) & 255;
    int32_t ry = (g_3d.ry >> 4) & 255;
    int32_t rz = (g_3d.rz >> 4) & 255;

    if (g_3d.model == 0) {
        int32_t sx[8], sy[8], sz[8];
        for (int i = 0; i < 8; i++) {
            project_vec(g_cube_v[i], rx, ry, rz, vcx, vcy, &sx[i], &sy[i], &sz[i]);
        }
        if (g_3d.shaded) {
            uint32_t fcols[6] = {
                rgb(0, 205, 255), rgb(255, 55, 175), rgb(115, 70, 255),
                rgb(0, 235, 170), rgb(255, 165, 45), rgb(65, 140, 255)
            };
            for (int f = 0; f < 6; f++) {
                uint8_t a = g_cube_f[f][0], b = g_cube_f[f][1], c = g_cube_f[f][2], d = g_cube_f[f][3];
                gfx_fill_triangle_alpha(sx[a], sy[a], sx[b], sy[b], sx[c], sy[c], fcols[f], 52);
                gfx_fill_triangle_alpha(sx[a], sy[a], sx[c], sy[c], sx[d], sy[d], fcols[f], 52);
            }
        }
        for (int e = 0; e < 12; e++) {
            uint8_t a = g_cube_e[e][0], b = g_cube_e[e][1];
            uint32_t col = (e < 4) ? rgb(0, 245, 255) : (e < 8 ? rgb(255, 75, 195) : rgb(155, 130, 255));
            gfx_draw_thick_line(sx[a], sy[a], sx[b], sy[b], 2, col);
        }
        for (int i = 0; i < 8; i++) {
            gfx_fill_circle(sx[i], sy[i], 4, rgb(255, 255, 255));
        }
    } else if (g_3d.model == 1) {
        int32_t sx[6], sy[6], sz[6];
        for (int i = 0; i < 6; i++) {
            project_vec(g_oct_v[i], rx, ry, rz, vcx, vcy, &sx[i], &sy[i], &sz[i]);
        }
        if (g_3d.shaded) {
            for (int f = 0; f < 8; f++) {
                uint8_t a = g_oct_f[f][0], b = g_oct_f[f][1], c = g_oct_f[f][2];
                uint32_t fc = (f < 4) ? rgb(0, 210, 255) : rgb(225, 55, 190);
                gfx_fill_triangle_alpha(sx[a], sy[a], sx[b], sy[b], sx[c], sy[c], fc, 58);
            }
        }
        for (int e = 0; e < 12; e++) {
            uint8_t a = g_oct_e[e][0], b = g_oct_e[e][1];
            gfx_draw_thick_line(sx[a], sy[a], sx[b], sy[b], 2,
                                (e < 8) ? rgb(0, 245, 255) : rgb(255, 95, 200));
        }
        for (int i = 0; i < 6; i++) gfx_fill_circle(sx[i], sy[i], 4, rgb(255, 255, 255));
    } else {
        render_torus(vcx, vcy, rx, ry, rz);
    }

    /* Bottom telemetry overlay */
    char info[64];
    const char* mnames[3] = { "Neon Cube (8v/12e)", "Octahedron (6v/12e)", "Neon Torus (112v)" };
    ksnprintf(info, sizeof(info), "%s | Drag mouse to orbit", mnames[g_3d.model]);
    gfx_draw_text(cx + 10, cy + ch - 20, info, rgb(135, 195, 235));
}

static void studio3d_mouse(Window* win, int32_t lx, int32_t ly, const MouseState* m) {
    (void)win;
    if (m->left_pressed && ly < 34) {
        int32_t bx = 8;
        for (int i = 0; i < 5; i++) {
            int32_t bw = (i < 3) ? 58 : 64;
            if (lx >= bx && lx < bx + bw && ly >= 6 && ly < 28) {
                if (i < 3) g_3d.model = i;
                else if (i == 3) g_3d.shaded = !g_3d.shaded;
                else g_3d.auto_spin = !g_3d.auto_spin;
                audio_play_click();
                return;
            }
            bx += bw + 6;
        }
    }

    if (m->left_pressed && ly >= 34) {
        g_3d.dragging = true;
        g_3d.last_mx = lx;
        g_3d.last_my = ly;
    } else if (!m->left) {
        g_3d.dragging = false;
    }

    if (g_3d.dragging && m->left) {
        g_3d.ry += (lx - g_3d.last_mx) * 8;
        g_3d.rx += (ly - g_3d.last_my) * 8;
        g_3d.last_mx = lx;
        g_3d.last_my = ly;
    }
}

static void studio3d_tick(Window* win, uint32_t dt_ms) {
    (void)win;
    if (g_3d.auto_spin && !g_3d.dragging) {
        g_3d.ry += (int32_t)dt_ms / 2;
        g_3d.rx += (int32_t)dt_ms / 4;
        g_3d.rz += (int32_t)dt_ms / 7;
    }
}

void app_3d_register(void) {
    g_3d.rx = 320;
    g_3d.ry = 510;
    g_3d.rz = 120;
    g_3d.model = 2; /* Start on stunning glowing Neon Torus! */
    g_3d.auto_spin = true;
    g_3d.shaded = true;
    g_3d.dragging = false;

    wm_register_app(APP_3D, "Neon3D - Real-Time 3D Engine",
                    536, 194, 460, 385, rgb(255, 70, 190),
                    studio3d_render, studio3d_mouse, NULL, studio3d_tick, &g_3d);
}
