/* PS5 Cleanup - Oberfläche am Fernseher
 * Copyright (C) 2026 da_Chris86 - Lizenz: GPL-3.0-or-later (siehe LICENSE und LIZENZ_ZUSATZ.txt)
 *
 * gpu_zeichnen.c - NEU 2.0: Grundbausteine der Oberfläche auf dem Grafikchip (siehe gpu_zeichnen.h).
 * Jeder Baustein wird ein "Eintrag" (Rechteck auf dem Bildschirm + Angaben zur Form). Alle Einträge eines Bildes gehen in Stapeln
 * (gleicher Ausschnitt, gleiches Bild) an den Chip; ein einziges Programm auf dem Chip rechnet je Bildpunkt die Form wie stil_11.h:
 * Abstand zum Rand -> Bedeckung, Verlauf, Milchglas, Glanzlinie, Rand. Bei Skala 1 entspricht das der Prozessor-Fassung.
 */
#define GL_GLEXT_PROTOTYPES 1
#include <GL/glcorearb.h>
#include "gpu_zeichnen.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>

enum { K_RECHTECK, K_FLAECHE, K_LEUCHTEN, K_KREIS, K_RING, K_BOGEN, K_STRICH, K_BILD, K_GLYPH, K_HG, K_HGMISCH, K_ALT };

typedef struct {
    float quad[4];   /* Rechteck auf dem Bildschirm (logisch) */
    float form[4];   /* Form: x, y, w, h  |  Kreis: cx, cy, r, d  |  Strich: ax, ay, bx, by */
    float p[4];      /* Art, r, d oder R, Merkmale (1 = Milchglas) */
    float c0[4], c1[4], c2[4];   /* Farben (rgb 0..1, Deckkraft) */
    float g[4];      /* Verlauf: Grad, Lage der Mitte, Stufen, Glanz-Deckkraft */
    float rd[4];     /* Randfarbe, Rand oben */
    float gl[4];     /* Glanzfarbe, Rand unten */
    float uv[4];     /* Textur-Ausschnitt | Bogen: Start, Länge */
} eintrag;
#define ATTR (sizeof(eintrag) / (4 * sizeof(float)))

typedef struct { int erster, anzahl; GLuint tex; int cx0, cy0, cx1, cy1; } stapel;

static struct {
    int lw, lh, zw, zh; float s;
    gz_glyph_fn glyph;
    GLuint prog, vao, vbo, vbo1, vbos[8]; int vbo_i; GLuint vbo1s[4]; int vbo1_i; GLuint fbo, fbo2[2], fbo_tex[2], alt_tex, hg_tex, uns_tex, atlas, leer_tex; int fl;   /* fl: in welche der beiden Flächen gezeichnet wird */
    GLint u_log, u_s, u_ziel, u_kw;
    /* 2.0 Spielbild (wie der PS5-Startbildschirm): zwei Plätze zum Überblenden, je Bild + unscharfe Fassung fürs Milchglas */
    struct { char id[16]; GLuint t, u; float w, ziel; } ku[2];
    GLuint p2, vao2, k_fbo, k_tmp[2]; GLint p2_modus, p2_schritt, p2_faktor; double k_zeit;
    eintrag *e; int en, ecap;
    stapel *st; int sn, scap;
    int cx0, cy0, cx1, cy1; GLuint tex_jetzt;
    bool alt_da, neuer_stapel, direkt;
    char fehler[256];
} G;

/* ------------------------------------------------------------------ Programm auf dem Chip */
static const char *VS =
    "#version 450 core\n"
    "layout(location=0) in vec4 a_quad; layout(location=1) in vec4 a_form; layout(location=2) in vec4 a_p;\n"
    "layout(location=3) in vec4 a_c0; layout(location=4) in vec4 a_c1; layout(location=5) in vec4 a_c2;\n"
    "layout(location=6) in vec4 a_g; layout(location=7) in vec4 a_rd; layout(location=8) in vec4 a_gl; layout(location=9) in vec4 a_uv;\n"
    "uniform vec2 u_log;\n"
    "flat out vec4 v_form, v_p, v_c0, v_c1, v_c2, v_g, v_rd, v_gl, v_uv; out vec2 v_tex;\n"
    "void main(){ vec2 c = vec2(float(gl_VertexID & 1), float(gl_VertexID >> 1));\n"
    "  vec2 pos = a_quad.xy + c * a_quad.zw;\n"
    "  gl_Position = vec4(pos.x / u_log.x * 2.0 - 1.0, 1.0 - pos.y / u_log.y * 2.0, 0.0, 1.0);\n"
    "  v_form=a_form; v_p=a_p; v_c0=a_c0; v_c1=a_c1; v_c2=a_c2; v_g=a_g; v_rd=a_rd; v_gl=a_gl; v_uv=a_uv;\n"
    "  v_tex = mix(a_uv.xy, a_uv.zw, c); }\n";

static const char *FS =
    "#version 450 core\n"
    "flat in vec4 v_form, v_p, v_c0, v_c1, v_c2, v_g, v_rd, v_gl, v_uv; in vec2 v_tex;\n"
    "uniform vec2 u_log; uniform float u_s; uniform vec2 u_ziel;\n"
    "layout(binding=0) uniform sampler2D u_bild; layout(binding=1) uniform sampler2D u_atlas;\n"
    "layout(binding=2) uniform sampler2D u_hg; layout(binding=3) uniform sampler2D u_uns; layout(binding=4) uniform sampler2D u_alt;\n"
    "layout(binding=5) uniform sampler2D u_kA; layout(binding=6) uniform sampler2D u_kB; layout(binding=7) uniform sampler2D u_kuA; layout(binding=8) uniform sampler2D u_kuB;\n"
    "uniform vec2 u_kw;\n"   /* 2.0 Spielbild: Anteil von Bild A und B am Hintergrund (Rest = eigenes Hintergrundbild) */
    "out vec4 o;\n"
    "const float KUNST_HELL = 0.58;\n"   /* Spielbild abgedunkelt, damit Schrift auf dem Hintergrund lesbar bleibt */
    "vec3 hgf(vec2 uv){ vec3 c = texture(u_hg, uv).rgb; float w = u_kw.x + u_kw.y; if (w <= 0.0) return c;\n"
    "  return c * (1.0 - w) + (texture(u_kA, uv).rgb * u_kw.x + texture(u_kB, uv).rgb * u_kw.y) * KUNST_HELL; }\n"
    "vec3 unsf(vec2 uv){ vec3 c = texture(u_uns, uv).rgb; float w = u_kw.x + u_kw.y; if (w <= 0.0) return c;\n"
    "  return c * (1.0 - w) + (texture(u_kuA, uv).rgb * u_kw.x + texture(u_kuB, uv).rgb * u_kw.y) * (KUNST_HELL * 1.12); }\n"
    "float sd_rr(vec2 p, vec4 f, float r){ vec2 h = f.zw * 0.5; vec2 q = abs(p - (f.xy + h)) - (h - r);\n"
    "  return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r; }\n"
    "vec4 ueber(vec4 s, vec3 c, float a){ return vec4(c * a, a) + s * (1.0 - a); }\n"
    "void verlauf(float t, out vec3 c, out float a){ int n = int(v_g.z + 0.5);\n"
    "  if (n <= 1) { c = v_c0.rgb; a = v_c0.a; return; }\n"
    "  vec4 A = v_c0, B = v_c1; float p0 = 0.0, p1 = (n == 2) ? 1.0 : v_g.y;\n"
    "  if (n == 3 && t > v_g.y) { A = v_c1; B = v_c2; p0 = v_g.y; p1 = 1.0; }\n"
    "  float s = clamp((t - p0) / max(p1 - p0, 1e-6), 0.0, 1.0); c = mix(A.rgb, B.rgb, s); a = mix(A.a, B.a, s); }\n"
    "void main(){\n"
    "  vec2 p = vec2(gl_FragCoord.x, u_ziel.y - gl_FragCoord.y) / u_s;\n"
    "  int k = int(v_p.x + 0.5);\n"
    "  if (k == 0) { o = vec4(v_c0.rgb * v_c0.a, v_c0.a); return; }\n"
    "  if (k == 1) {\n"
    "    float r = v_p.y, d = v_p.z; float dist = sd_rr(p, v_form, r);\n"
    "    float cov = clamp(0.5 - dist * u_s, 0.0, 1.0); if (cov <= 0.0) discard;\n"
    "    float rad = v_g.x * 3.14159265 / 180.0; vec2 dir = vec2(sin(rad), -cos(rad));\n"
    "    float halb = max(abs(dir.x) * v_form.z * 0.5 + abs(dir.y) * v_form.w * 0.5, 1.0);\n"
    "    float t = dot(p - (v_form.xy + v_form.zw * 0.5), dir) / (2.0 * halb) + 0.5;\n"
    "    vec3 fc; float fa; verlauf(t, fc, fa);\n"
    "    vec4 s;\n"
    "    if (v_p.w > 0.5) { vec3 u = unsf(p / u_log); s = vec4(mix(u, fc, fa) * cov, cov); }\n"
    "    else s = vec4(fc * fa * cov, fa * cov);\n"
    "    float ry = p.y - v_form.y;\n"
    "    if (v_g.w > 0.0 && ry >= d && ry < d + 1.0 && dist < -d) s = ueber(s, v_gl.rgb, v_g.w * cov);\n"
    "    if (d > 0.0 && dist > -d) { float ty = ry / v_form.w;\n"
    "      float ra = v_rd.w + (v_gl.w - v_rd.w) * (ty < 0.35 ? ty / 0.35 : 1.0);\n"
    "      float kk = dist > -d + 1.0 ? 1.0 : dist + d; if (kk > 0.0) s = ueber(s, v_rd.rgb, ra * cov); }\n"
    "    o = s; return; }\n"
    "  if (k == 2) { float dist = sd_rr(p, v_form, v_p.y); float R = v_p.z; if (dist <= 0.0 || dist >= R) discard;\n"
    "    float kk = 1.0 - dist / R; float a = v_c0.a * kk * kk; o = vec4(v_c0.rgb * a, a); return; }\n"
    "  if (k == 3) { float a = clamp((v_form.z - length(p - v_form.xy)) * u_s + 0.5, 0.0, 1.0) * v_c0.a; if (a <= 0.0) discard;\n"
    "    o = vec4(v_c0.rgb * a, a); return; }\n"
    "  if (k == 4 || k == 5) { vec2 dd = p - v_form.xy; float h = v_form.w * 0.5;\n"
    "    if (k == 5) { float w = atan(dd.x, -dd.y); if (w < 0.0) w += 6.2831853; float rel = w - v_uv.x; if (rel < 0.0) rel += 6.2831853;\n"
    "      if (rel > v_uv.y) discard; }\n"
    "    float a = clamp((h - abs(length(dd) - v_form.z)) * u_s + 0.5, 0.0, 1.0) * v_c0.a; if (a <= 0.0) discard;\n"
    "    o = vec4(v_c0.rgb * a, a); return; }\n"
    "  if (k == 6) { vec2 A = v_form.xy, V = v_form.zw - v_form.xy; vec2 q = p - A; float ll = dot(V, V);\n"
    "    float t = ll > 0.0 ? clamp(dot(q, V) / ll, 0.0, 1.0) : 0.0; float h = v_p.z * 0.5;\n"
    "    float a = clamp((h - length(q - t * V)) * u_s + 0.5, 0.0, 1.0) * v_c0.a; if (a <= 0.0) discard;\n"
    "    o = vec4(v_c0.rgb * a, a); return; }\n"
    "  if (k == 7) { vec4 b = texture(u_bild, v_tex); float bed = 1.0;\n"
    "    if (v_p.y > 0.0) { bed = clamp(0.5 - sd_rr(p, v_form, v_p.y) * u_s, 0.0, 1.0); if (bed <= 0.0) discard; }\n"
    "    o = b * (v_c0.a * bed); return; }\n"
    "  if (k == 8) { float a = texture(u_atlas, v_tex).r * v_c0.a; if (a <= 0.0) discard; o = vec4(v_c0.rgb * a, a); return; }\n"
    "  if (k == 9) { o = vec4(hgf(p / u_log), 1.0); return; }\n"
    "  if (k == 10) { float a = v_c0.a; o = vec4(hgf(p / u_log) * a, a); return; }\n"
    "  if (k == 11) { float a = v_c0.a; o = vec4(texture(u_alt, vec2(gl_FragCoord.x, gl_FragCoord.y) / u_ziel).rgb * a, a); return; }\n"
    "  discard; }\n";

/* 2.0: kleines Programm für das Milchglas des Spielbilds - verkleinern (Mittel über die Fläche) und Kastenfilter wie unscharf_bauen */
static const char *VS2 =
    "#version 450 core\n"
    "out vec2 v_uv; void main(){ vec2 c = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2)); v_uv = c; gl_Position = vec4(c * 2.0 - 1.0, 0.0, 1.0); }\n";
static const char *FS2 =
    "#version 450 core\n"
    "in vec2 v_uv; layout(binding=0) uniform sampler2D u_q; uniform int u_modus; uniform vec2 u_schritt; uniform float u_faktor; out vec4 o;\n"
    "void main(){ vec3 s = vec3(0.0); float n = 0.0;\n"
    "  if (u_modus == 0) { for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) { s += texture(u_q, v_uv + (vec2(i, j) - 1.5) * u_schritt).rgb; n += 1.0; } }\n"
    "  else { ivec2 g = ivec2(gl_FragCoord.xy), gr = textureSize(u_q, 0); ivec2 d = u_modus == 1 ? ivec2(1, 0) : ivec2(0, 1);\n"
    "    for (int k = -4; k <= 4; k++) { ivec2 q = g + d * k; if (q.x < 0 || q.y < 0 || q.x >= gr.x || q.y >= gr.y) continue; s += texelFetch(u_q, q, 0).rgb; n += 1.0; } }\n"
    "  o = vec4(min(s / n * u_faktor, vec3(1.0)), 1.0); }\n";

static GLuint shader_bauen(GLenum art, const char *q)
{
    GLuint s = glCreateShader(art); glShaderSource(s, 1, &q, NULL); glCompileShader(s);
    GLint ok = 0; glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) { glGetShaderInfoLog(s, sizeof G.fehler, NULL, G.fehler); glDeleteShader(s); return 0; }
    return s;
}

/* Vor dem Lesen einer eben beschriebenen eigenen Fläche (Überblenden, unscharfes Spielbild): Schreiben erst abschließen lassen */
static void flaeche_fertig(void)
{
    glMemoryBarrier(GL_ALL_BARRIER_BITS); glTextureBarrier();
}
/* ------------------------------------------------------------------ Glyphen-Atlas (eine Graustufen-Textur, Regale von links nach rechts) */
#define ATLAS 2048
#define GLY_N 8192
typedef struct { int belegt, f, px, cp, x, y, w, h, xoff, yoff; } gly;
static gly gtab[GLY_N];
static int at_x, at_y, at_zeile;
static void atlas_leeren(void) { memset(gtab, 0, sizeof gtab); at_x = at_y = at_zeile = 0; }
static gly *gly_holen(int f, int px, int cp)
{
    unsigned hsh = (unsigned)(cp * 2654435761u) ^ (unsigned)(px * 97) ^ (unsigned)(f * 7919);
    for (int i = 0; i < GLY_N; i++) {
        gly *g = &gtab[(hsh + i) % GLY_N];
        if (g->belegt && g->f == f && g->px == px && g->cp == cp) return g;
        if (g->belegt) continue;
        int w = 0, h = 0, xo = 0, yo = 0;
        unsigned char *b = G.glyph ? G.glyph(f, px, cp, &w, &h, &xo, &yo) : NULL;
        if (at_x + w + 1 > ATLAS) { at_x = 0; at_y += at_zeile + 1; at_zeile = 0; }
        if (at_y + h + 1 > ATLAS) { free(b); return NULL; }   /* voll: dieses Bild ohne das Zeichen, beim nächsten Bild neu (gz_beginn) */
        g->belegt = 1; g->f = f; g->px = px; g->cp = cp; g->x = at_x; g->y = at_y; g->w = w; g->h = h; g->xoff = xo; g->yoff = yo;
        if (b && w > 0 && h > 0) {
            glBindTexture(GL_TEXTURE_2D, G.atlas); glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
            glTexSubImage2D(GL_TEXTURE_2D, 0, at_x, at_y, w, h, GL_RED, GL_UNSIGNED_BYTE, b);
        }
        free(b);
        at_x += w + 1; if (h > at_zeile) at_zeile = h;
        return g;
    }
    return NULL;
}
static bool atlas_voll;

/* ------------------------------------------------------------------ Bilder als Texturen (Schlüssel -> Textur) */
#define TEX_N 1024
typedef struct { const void *k; GLuint t; int w, h, tw, th; } texe;   /* w, h: Bild; tw, th: Textur (verkleinert, siehe gz_bild) */
static texe ttab[TEX_N];
static texe *tex_suchen(const void *k, bool neu)
{
    size_t hsh = ((size_t)k >> 4) * 2654435761u;
    for (int i = 0; i < TEX_N; i++) {
        texe *t = &ttab[(hsh + i) % TEX_N];
        if (t->k == k) return t;
        if (!t->k) { if (!neu) return NULL; t->k = k; return t; }
    }
    return NULL;
}
void gz_bild_vergessen(const void *k)
{
    if (!k) return;
    texe *t = tex_suchen(k, false); if (!t) return;   /* F-073: auch ein Platz ohne Textur wird frei */
    if (t->t) glDeleteTextures(1, &t->t);
    /* aus der offenen Adressierung entfernen: Folge neu einsortieren */
    size_t hsh = ((size_t)k >> 4) * 2654435761u; int i0 = (int)((size_t)(t - ttab));
    t->k = NULL; t->t = 0;
    for (int j = 1; j < TEX_N; j++) {
        texe *n = &ttab[(i0 + j) % TEX_N]; if (!n->k) break;
        texe m = *n; n->k = NULL; n->t = 0; texe *z = tex_suchen(m.k, true); if (z) *z = m;
    }
    (void)hsh;
}
static GLuint tex_neu(int w, int h, GLenum ifmt, GLenum fmt, const void *daten, bool mip)
{
    GLuint t; glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D, t);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, (GLint)ifmt, w, h, 0, fmt, GL_UNSIGNED_BYTE, daten);
    (void)mip;   /* 2.0 (PS5-Messung 23.12.): keine Mip-Stufen - damit verlassen Texturen bei ps5-opengl den schnellen Weg; Bilder
                  * werden stattdessen beim Hochladen auf ihre Zeichengröße verkleinert (gz_bild) */
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return t;
}

/* ------------------------------------------------------------------ Start */
const char *gz_fehler(void) { return G.fehler; }
float gz_skala(void) { return G.s; }
bool gz_start(int lw, int lh, int zw, int zh, gz_glyph_fn glyph)
{
    G.lw = lw; G.lh = lh; G.zw = zw; G.zh = zh; G.s = (float)zw / (float)lw; G.glyph = glyph;
    GLuint vs = shader_bauen(GL_VERTEX_SHADER, VS); if (!vs) return false;
    GLuint fs = shader_bauen(GL_FRAGMENT_SHADER, FS); if (!fs) return false;
    G.prog = glCreateProgram(); glAttachShader(G.prog, vs); glAttachShader(G.prog, fs); glLinkProgram(G.prog);
    GLint ok = 0; glGetProgramiv(G.prog, GL_LINK_STATUS, &ok);
    if (!ok) { glGetProgramInfoLog(G.prog, sizeof G.fehler, NULL, G.fehler); return false; }
    glDeleteShader(vs); glDeleteShader(fs);
    G.u_log = glGetUniformLocation(G.prog, "u_log"); G.u_s = glGetUniformLocation(G.prog, "u_s"); G.u_ziel = glGetUniformLocation(G.prog, "u_ziel");
    G.u_kw = glGetUniformLocation(G.prog, "u_kw");
    {   /* 2.0: Programm fürs Milchglas des Spielbilds */
        GLuint v2 = shader_bauen(GL_VERTEX_SHADER, VS2); if (!v2) return false;
        GLuint f2 = shader_bauen(GL_FRAGMENT_SHADER, FS2); if (!f2) return false;
        G.p2 = glCreateProgram(); glAttachShader(G.p2, v2); glAttachShader(G.p2, f2); glLinkProgram(G.p2);
        GLint ok2 = 0; glGetProgramiv(G.p2, GL_LINK_STATUS, &ok2); if (!ok2) { glGetProgramInfoLog(G.p2, sizeof G.fehler, NULL, G.fehler); return false; }
        glDeleteShader(v2); glDeleteShader(f2);
        G.p2_modus = glGetUniformLocation(G.p2, "u_modus"); G.p2_schritt = glGetUniformLocation(G.p2, "u_schritt"); G.p2_faktor = glGetUniformLocation(G.p2, "u_faktor");
        glGenVertexArrays(1, &G.vao2); glGenFramebuffers(1, &G.k_fbo);
    }
    glGenVertexArrays(1, &G.vao); glBindVertexArray(G.vao);
    glGenBuffers(8, G.vbos); glGenBuffers(4, G.vbo1s); G.vbo = G.vbos[0]; glBindBuffer(GL_ARRAY_BUFFER, G.vbo);
    for (unsigned i = 0; i < ATTR; i++) {
        glEnableVertexAttribArray(i);
        glVertexAttribPointer(i, 4, GL_FLOAT, GL_FALSE, sizeof(eintrag), (const void *)(i * 4 * sizeof(float)));
        glVertexAttribDivisor(i, 1);
    }
    /* eigene Fläche in Zielgröße */
    /* 2.0: zwei Flächen im Wechsel - "altes Bild merken" (Überblenden) tauscht nur die Rollen, statt 33 MB zu kopieren */
    G.fbo_tex[0] = tex_neu(zw, zh, GL_RGBA8, GL_RGBA, NULL, false); G.fbo_tex[1] = tex_neu(zw, zh, GL_RGBA8, GL_RGBA, NULL, false); G.fl = 0;
    /* PS5-Test 23.12.2026: ein Framebuffer je Fläche - das Umhängen der Textur an einen einzigen Framebuffer übernahm die Konsole nicht
     * zuverlässig (gezeigt wurde ein alter Stand, Kästen und Bilder fehlten) */
    glGenFramebuffers(2, G.fbo2);
    for (int i = 1; i >= 0; i--) {
        glBindFramebuffer(GL_FRAMEBUFFER, G.fbo2[i]);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, G.fbo_tex[i], 0);
        if (i && glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) { snprintf(G.fehler, sizeof G.fehler, "Framebuffer 2 unvollständig"); return false; }
    }
    G.fbo = G.fbo2[0];
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) { snprintf(G.fehler, sizeof G.fehler, "Framebuffer unvollständig"); return false; }
    { unsigned char z[4] = { 0, 0, 0, 255 }; G.leer_tex = tex_neu(1, 1, GL_RGBA8, GL_RGBA, z, false); }
    { unsigned char *n = calloc(ATLAS, ATLAS); G.atlas = tex_neu(ATLAS, ATLAS, GL_R8, GL_RED, n, false); free(n); }
    G.hg_tex = G.uns_tex = G.leer_tex;
    atlas_leeren();
    return true;
}
void gz_hintergrund_setzen(const unsigned char *rgba, int w, int h, const unsigned char *uns, int uw, int uh)
{
    if (rgba) G.hg_tex = tex_neu(w, h, GL_RGBA8, GL_RGBA, rgba, false);
    if (uns) {   /* 2.0: als RGBA hochladen - dreikanalige Texturen sind auf dem Chip kein natives Format */
        unsigned char *v = malloc((size_t)uw * uh * 4);
        if (v) { for (size_t i = 0; i < (size_t)uw * uh; i++) { v[i*4] = uns[i*3]; v[i*4+1] = uns[i*3+1]; v[i*4+2] = uns[i*3+2]; v[i*4+3] = 255; }
                 G.uns_tex = tex_neu(uw, uh, GL_RGBA8, GL_RGBA, v, false); free(v); }
    }
}

/* ------------------------------------------------------------------ Befehlsliste */
static void farbe(float *c, uint32_t rgb, float a) { c[0] = ((rgb >> 16) & 255) / 255.f; c[1] = ((rgb >> 8) & 255) / 255.f; c[2] = (rgb & 255) / 255.f; c[3] = a; }
bool gz_kunst_schritt(void);
static void tex_weg_leeren(void);
void gz_beginn(void)
{
    tex_weg_leeren();
    G.en = 0; G.sn = 0; G.cx0 = 0; G.cy0 = 0; G.cx1 = 1 << 30; G.cy1 = 1 << 30; G.tex_jetzt = 0;
    if (atlas_voll) { atlas_leeren(); atlas_voll = false; }
    gz_kunst_schritt();   /* 2.0: Spielbild weiter überblenden */
}
void gz_clip(int x0, int y0, int x1, int y1) { G.cx0 = x0; G.cy0 = y0; G.cx1 = x1; G.cy1 = y1; }
static eintrag *neu(int art, GLuint tex, float qx, float qy, float qw, float qh)
{
    /* außerhalb des Ausschnitts? dann gar nicht erst zeichnen */
    if (qx + qw <= G.cx0 || qy + qh <= G.cy0 || qx >= G.cx1 || qy >= G.cy1 || qw <= 0 || qh <= 0) return NULL;
    if (G.en == G.ecap) { int n = G.ecap ? G.ecap * 2 : 4096; eintrag *e = realloc(G.e, sizeof(eintrag) * (size_t)n); if (!e) return NULL; G.e = e; G.ecap = n; }
    stapel *s = G.sn ? &G.st[G.sn - 1] : NULL;
    if (!s || G.neuer_stapel || s->tex != tex || s->cx0 != G.cx0 || s->cy0 != G.cy0 || s->cx1 != G.cx1 || s->cy1 != G.cy1) {
        if (G.sn == G.scap) { int n = G.scap ? G.scap * 2 : 256; stapel *t = realloc(G.st, sizeof(stapel) * (size_t)n); if (!t) return NULL; G.st = t; G.scap = n; }
        G.neuer_stapel = false;
        s = &G.st[G.sn++]; s->erster = G.en; s->anzahl = 0; s->tex = tex; s->cx0 = G.cx0; s->cy0 = G.cy0; s->cx1 = G.cx1; s->cy1 = G.cy1;
    }
    eintrag *e = &G.e[G.en++]; s->anzahl++;
    memset(e, 0, sizeof *e);
    e->quad[0] = qx; e->quad[1] = qy; e->quad[2] = qw; e->quad[3] = qh; e->p[0] = (float)art;
    return e;
}
void gz_rechteck(float x, float y, float w, float h, uint32_t rgb, float a)
{ eintrag *e = neu(K_RECHTECK, 0, x, y, w, h); if (e) farbe(e->c0, rgb, a); }
void gz_flaeche_zeichnen(float x, float y, float w, float h, float r, const gz_flaeche *f)
{
    if (w <= 0 || h <= 0) return;
    if (r * 2 > w) r = w / 2; if (r * 2 > h) r = h / 2;
    eintrag *e = neu(K_FLAECHE, 0, x - 1, y - 1, w + 2, h + 2); if (!e) return;
    e->form[0] = x; e->form[1] = y; e->form[2] = w; e->form[3] = h;
    e->p[1] = r; e->p[2] = (float)f->d; e->p[3] = f->glas && G.uns_tex != G.leer_tex ? 1.f : 0.f;
    int n = f->fuell.n < 1 ? 1 : f->fuell.n > 3 ? 3 : f->fuell.n;
    farbe(e->c0, f->fuell.f[0], f->fuell.a[0]);
    if (n > 1) farbe(e->c1, f->fuell.f[1], f->fuell.a[1]);
    if (n > 2) farbe(e->c2, f->fuell.f[2], f->fuell.a[2]);
    e->g[0] = f->fuell.grad; e->g[1] = n == 3 ? f->fuell.pos[1] : 1.f; e->g[2] = (float)n; e->g[3] = f->glanz;
    farbe(e->rd, f->rand, f->rand_oben); farbe(e->gl, f->glanz_f, f->rand_unten);
}
void gz_leuchten(float x, float y, float w, float h, float r, float R, uint32_t rgb, float a)
{
    if (R <= 0) return;
    eintrag *e = neu(K_LEUCHTEN, 0, x - R, y - R, w + 2 * R, h + 2 * R); if (!e) return;
    e->form[0] = x; e->form[1] = y; e->form[2] = w; e->form[3] = h; e->p[1] = r; e->p[2] = R; farbe(e->c0, rgb, a);
}
void gz_kreis(float cx, float cy, float r, uint32_t rgb, float a)
{ eintrag *e = neu(K_KREIS, 0, cx - r - 1, cy - r - 1, 2 * r + 2, 2 * r + 2); if (!e) return; e->form[0] = cx; e->form[1] = cy; e->form[2] = r; farbe(e->c0, rgb, a); }
void gz_ring(float cx, float cy, float r, float d, uint32_t rgb, float a)
{
    float q = r + d / 2 + 1;
    eintrag *e = neu(K_RING, 0, cx - q, cy - q, 2 * q, 2 * q); if (!e) return;
    e->form[0] = cx; e->form[1] = cy; e->form[2] = r; e->form[3] = d; farbe(e->c0, rgb, a);
}
void gz_bogen(float cx, float cy, float r, float d, float start, float laenge, uint32_t rgb, float a)
{
    const float V = 6.2831853f; start = fmodf(start, V); if (start < 0) start += V;
    float q = r + d / 2 + 1;
    eintrag *e = neu(K_BOGEN, 0, cx - q, cy - q, 2 * q, 2 * q); if (!e) return;
    e->form[0] = cx; e->form[1] = cy; e->form[2] = r; e->form[3] = d; e->uv[0] = start; e->uv[1] = laenge; farbe(e->c0, rgb, a);
}
void gz_strich(float ax, float ay, float bx, float by, float d, uint32_t rgb, float a)
{
    float h = d / 2 + 1, x0 = fminf(ax, bx) - h, y0 = fminf(ay, by) - h, x1 = fmaxf(ax, bx) + h, y1 = fmaxf(ay, by) + h;
    eintrag *e = neu(K_STRICH, 0, x0, y0, x1 - x0, y1 - y0); if (!e) return;
    e->form[0] = ax; e->form[1] = ay; e->form[2] = bx; e->form[3] = by; e->p[2] = d; farbe(e->c0, rgb, a);
}
void gz_hg(void) { eintrag *e = neu(K_HG, 0, 0, 0, (float)G.lw, (float)G.lh); (void)e; }
void gz_hg_misch(float x, float y, float w, float h, float a) { eintrag *e = neu(K_HGMISCH, 0, x, y, w, h); if (e) e->c0[3] = a; }
void gz_abdunkeln(float faktor) { gz_rechteck(0, 0, (float)G.lw, (float)G.lh, 0x000000, 1.f - faktor); }
bool gz_bild_da(const void *k) { texe *t = k ? tex_suchen(k, false) : NULL; return t && t->t; }
static void tex_soll(int bw, int bh, float w, float h, int *tw, int *th)   /* Texturgröße: so groß, wie das Bild gezeichnet wird, nie größer als das Bild */
{
    *tw = (int)ceilf(w * G.s); *th = (int)ceilf(h * G.s);
    if (*tw > bw) *tw = bw;
    if (*th > bh) *th = bh;
    if (*tw < 1) *tw = 1;
    if (*th < 1) *th = 1;
}
/* F-073 (da_Chris86 30.12.2026 19:36: GTA VI, Valhalla und acht weitere Kacheln am Fernseher leer, im Browser da): gz_bild_da sagte "da", obwohl die Textur
 * für diese Größe zu klein oder von einem anderen Bild an derselben Speicherstelle war - gz_bild bekam dann keine Bildpunkte und zeichnete nichts, dauerhaft */
bool gz_bild_passt(const void *k, int bw, int bh, float w, float h)
{
    texe *t = k ? tex_suchen(k, false) : NULL; if (!t || !t->t || t->w != bw || t->h != bh) return false;
    int tw, th; tex_soll(bw, bh, w, h, &tw, &th); return tw <= t->tw && th <= t->th;
}
#ifdef TV_TEST
unsigned gz_test_leer, gz_test_fehler;
bool gz_test_inhalt(const void *k, unsigned char *p, size_t n, unsigned m[4])
{
    texe *t = tex_suchen(k, false); if (!t || !t->t || (size_t)t->tw * (size_t)t->th * 4 > n) return false;
    for (int i = 0; i < 8 && glGetError() != GL_NO_ERROR; i++) { }
    size_t z = (size_t)t->tw * (size_t)t->th; memset(p, 7, z * 4);
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, t->t); glPixelStorei(GL_PACK_ALIGNMENT, 1); glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, p);
    if (glGetError() != GL_NO_ERROR) return false;
    unsigned long long s[4] = { 0, 0, 0, 0 }; for (size_t i = 0; i < z; i++) for (int j = 0; j < 4; j++) s[j] += p[i * 4 + j];
    for (int j = 0; j < 4; j++) m[j] = (unsigned)(s[j] / z);
    return true;
}
int gz_test_zahl(void) { int n = 0; for (int i = 0; i < TEX_N; i++) if (ttab[i].k) n++; return n; }
bool gz_test_tex(const void *k, int *w, int *h, int *tw, int *th, unsigned *nr) { texe *t = tex_suchen(k, false); if (!t || !t->t) return false; *w = t->w; *h = t->h; *tw = t->tw; *th = t->th; *nr = t->t; return true; }
#endif
/* Flächenmittel: jedes Zielpixel ist der Durchschnitt der Quellpixel, die es bedeckt (vormultiplizierte Werte) */
static unsigned char *verkleinern(const unsigned char *q, int bw, int bh, int tw, int th)
{
    unsigned char *z = malloc((size_t)tw * th * 4); if (!z) return NULL;
    for (int y = 0; y < th; y++) {
        int y0 = (int)((long long)y * bh / th), y1 = (int)(((long long)(y + 1) * bh + th - 1) / th); if (y1 <= y0) y1 = y0 + 1; if (y1 > bh) y1 = bh;
        for (int x = 0; x < tw; x++) {
            int x0 = (int)((long long)x * bw / tw), x1 = (int)(((long long)(x + 1) * bw + tw - 1) / tw); if (x1 <= x0) x1 = x0 + 1; if (x1 > bw) x1 = bw;
            unsigned s0 = 0, s1 = 0, s2 = 0, s3 = 0, n = 0;
            for (int yy = y0; yy < y1; yy++) { const unsigned char *p = q + ((size_t)yy * bw + x0) * 4;
                for (int xx = x0; xx < x1; xx++, p += 4) { s0 += p[0]; s1 += p[1]; s2 += p[2]; s3 += p[3]; n++; } }
            unsigned char *o = z + ((size_t)y * tw + x) * 4; o[0] = (unsigned char)((s0 + n / 2) / n); o[1] = (unsigned char)((s1 + n / 2) / n); o[2] = (unsigned char)((s2 + n / 2) / n); o[3] = (unsigned char)((s3 + n / 2) / n);
        }
    }
    return z;
}
/* Prüfung 790 P3-1: die ersetzte Textur kann in der Liste dieses Bildes schon stehen - gelöscht wird sie erst zu Beginn des nächsten.
 * P3-2: nimmt der Chip Bilder dauerhaft nicht an, wird nicht endlos in jedem Bild neu versucht (gz_bild_aufgeben) */
static GLuint weg_t[64]; static int weg_n; static unsigned fehl_reihe;
static void tex_spaeter_weg(GLuint t) { if (weg_n < 64) weg_t[weg_n++] = t; else glDeleteTextures(1, &t); }
bool gz_bild_aufgeben(void) { return fehl_reihe >= 30; }
static texe *bild_textur(const void *k, const unsigned char *rgba, int bw, int bh, float w, float h)
{
    if (!k || bw <= 0 || bh <= 0 || w <= 0 || h <= 0) return NULL;
    texe *t = tex_suchen(k, true); if (!t) return NULL;
    /* 2.0: Textur höchstens so groß, wie das Bild gezeichnet wird (Bildpunkte am Ziel) - ohne Mip-Stufen sähe ein stark verkleinertes
     * Bild sonst flimmerig aus. Wird es später größer gezeichnet, kommt es neu (größer) auf den Chip. */
    int tw, th; tex_soll(bw, bh, w, h, &tw, &th);
    if (t->t && t->w == bw && t->h == bh && tw <= t->tw && th <= t->th) { tw = t->tw; th = t->th; }
    if (!t->t || t->w != bw || t->h != bh || tw != t->tw || th != t->th) {
        if (!rgba) return NULL;
        if (t->t) { tex_spaeter_weg(t->t); t->t = 0; }   /* F-073: scheitert der Speicher unten, darf die gelöschte Textur nicht als "da" gelten */
        /* vormultipliziert hochladen - wie bild11_zeilen, damit die Ränder durchsichtiger Bilder keinen Saum bekommen */
        unsigned char *v = malloc((size_t)bw * bh * 4); if (!v) return NULL;
        for (size_t i = 0; i < (size_t)bw * bh; i++) { unsigned al = rgba[i * 4 + 3]; v[i*4] = (unsigned char)(rgba[i*4] * al / 255); v[i*4+1] = (unsigned char)(rgba[i*4+1] * al / 255); v[i*4+2] = (unsigned char)(rgba[i*4+2] * al / 255); v[i*4+3] = (unsigned char)al; }
        if (tw < bw || th < bh) { unsigned char *kl = verkleinern(v, bw, bh, tw, th); free(v); v = kl; if (!v) return NULL; } else { tw = bw; th = bh; }
        for (int i = 0; i < 8 && glGetError() != GL_NO_ERROR; i++) { }
        t->t = tex_neu(tw, th, GL_RGBA8, GL_RGBA, v, false); t->w = bw; t->h = bh; t->tw = tw; t->th = th; free(v);
        if (glGetError() != GL_NO_ERROR) {   /* F-073: der Chip hat das Bild nicht angenommen - beim nächsten Bild noch einmal, nie eine leere Textur behalten */
            glDeleteTextures(1, &t->t); t->t = 0; fehl_reihe++;
#ifdef TV_TEST
            gz_test_fehler++;
#endif
            return NULL;
        }
        fehl_reihe = 0;
    }
    return t;
}
static void tex_weg_leeren(void) { if (weg_n) glDeleteTextures(weg_n, weg_t); weg_n = 0; }
void gz_bild_vorab(const void *k, const unsigned char *rgba, int bw, int bh, float w, float h) { bild_textur(k, rgba, bw, bh, w, h); }   /* NEU 2.0 (27.12.2026) */
void gz_bild(const void *k, const unsigned char *rgba, int bw, int bh, float x, float y, float w, float h, float r, float a)
{
    texe *t = bild_textur(k, rgba, bw, bh, w, h);
#ifdef TV_TEST
    if (!t) gz_test_leer++;
#endif
#if defined(MITSCHNITT) || defined(VORSCHAU)   /* nur Test (F-073): ein Bild, das da ist, aber nicht gezeichnet wurde - am Fernseher eine leere Kachel */
    if (!t) { static unsigned leer_n; if (leer_n++ < 400) printf("PS5 Cleanup: BILD LEER %d x %d in %.0f x %.0f bei %.0f, %.0f\n", bw, bh, (double)w, (double)h, (double)x, (double)y); }
#endif
    if (!t) return;
    eintrag *e = neu(K_BILD, t->t, x, y, w, h); if (!e) return;
    e->form[0] = x; e->form[1] = y; e->form[2] = w; e->form[3] = h; e->p[1] = r; e->c0[3] = a;
    e->uv[0] = 0; e->uv[1] = 0; e->uv[2] = 1; e->uv[3] = 1;
}
void gz_text_glyph(int f, int gr, int cp, float x, float y, uint32_t rgb, float a)
{
    int px = (int)(gr * G.s + .5f); if (px < 1) return;
    gly *g = gly_holen(f, px, cp); if (!g) { atlas_voll = true; return; }
    if (g->w <= 0 || g->h <= 0) return;
    float s = G.s;
    eintrag *e = neu(K_GLYPH, 0, x + g->xoff / s, y + g->yoff / s, g->w / s, g->h / s); if (!e) return;
    farbe(e->c0, rgb, a);
    e->uv[0] = (float)g->x / ATLAS; e->uv[1] = (float)g->y / ATLAS; e->uv[2] = (float)(g->x + g->w) / ATLAS; e->uv[3] = (float)(g->y + g->h) / ATLAS;
}

/* ------------------------------------------------------------------ Zeichnen */
static void stapel_zeichnen(int ab)
{
    glUseProgram(G.prog); glBindVertexArray(G.vao);
    glUniform2f(G.u_log, (float)G.lw, (float)G.lh); glUniform1f(G.u_s, G.s); glUniform2f(G.u_ziel, (float)G.zw, (float)G.zh);
    /* PS5-Test 23.12.2026: auf der Konsole las der Chip teils noch alte Einträge aus dem Puffer, der fürs nächste Bild schon neu befüllt
     * wurde (Kästen/Bilder fehlten, Ringe nur streifenweise) - darum je Zeichnen ein anderer von acht Puffern im Wechsel */
    G.vbo_i = (G.vbo_i + 1) & 7; G.vbo = G.vbos[G.vbo_i];
    glBindBuffer(GL_ARRAY_BUFFER, G.vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(sizeof(eintrag) * (size_t)(G.en ? G.en : 1)), G.e, GL_STREAM_DRAW);
    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, G.atlas);
    glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, G.hg_tex);
    glActiveTexture(GL_TEXTURE3); glBindTexture(GL_TEXTURE_2D, G.uns_tex);
    glActiveTexture(GL_TEXTURE4); glBindTexture(GL_TEXTURE_2D, G.alt_tex ? G.alt_tex : G.leer_tex);
    for (int i = 0; i < 2; i++) {   /* 2.0 Spielbild */
        bool da = G.ku[i].t && G.ku[i].w > 0;
        glActiveTexture(GL_TEXTURE5 + i); glBindTexture(GL_TEXTURE_2D, da ? G.ku[i].t : G.leer_tex);
        glActiveTexture(GL_TEXTURE7 + i); glBindTexture(GL_TEXTURE_2D, da ? G.ku[i].u : G.leer_tex);
    }
    glUniform2f(G.u_kw, G.ku[0].t ? G.ku[0].w : 0.f, G.ku[1].t ? G.ku[1].w : 0.f);
    glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA); glDisable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE);
    glEnable(GL_SCISSOR_TEST);
    for (int i = ab; i < G.sn; i++) {
        stapel *s = &G.st[i];
        int x0 = s->cx0 < 0 ? 0 : s->cx0, y0 = s->cy0 < 0 ? 0 : s->cy0, x1 = s->cx1 > G.lw ? G.lw : s->cx1, y1 = s->cy1 > G.lh ? G.lh : s->cy1;
        if (x1 <= x0 || y1 <= y0) continue;
        int sx0 = (int)floorf(x0 * G.s), sx1 = (int)ceilf(x1 * G.s), sy0 = (int)floorf(y0 * G.s), sy1 = (int)ceilf(y1 * G.s);
        glScissor(sx0, G.zh - sy1, sx1 - sx0, sy1 - sy0);
        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, s->tex ? s->tex : G.leer_tex);
        /* Attribute ab dem ersten Eintrag des Stapels */
        for (unsigned a = 0; a < ATTR; a++) glVertexAttribPointer(a, 4, GL_FLOAT, GL_FALSE, sizeof(eintrag), (const void *)(sizeof(eintrag) * (size_t)s->erster + a * 4 * sizeof(float)));
        glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, s->anzahl);
    }
    glDisable(GL_SCISSOR_TEST);
}
/* 2.0 (PS5-Test 23.12.2026): auf der Konsole wird direkt auf den Bildschirm gezeichnet. Der Umweg über eine eigene Fläche, die danach
 * auf den Bildschirm kam, ließ das Bild dort nach dem ersten Seitenwechsel stehen bleiben (halb gezeichnet, Kästen/Bilder fehlten); die
 * Kopie mit glBlitFramebuffer war richtig, kostete aber Sekunden. Die eigene Fläche bleibt für die PC-Vorschau (BILD) und das Überblenden. */
void gz_direkt(bool an) { G.direkt = an; }
static GLuint ziel_fb(void) { return G.direkt ? 0 : G.fbo; }
void gz_ende(void)
{
    glBindFramebuffer(GL_FRAMEBUFFER, ziel_fb()); glViewport(0, 0, G.zw, G.zh);
    glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT);
    stapel_zeichnen(0);
}
void gz_ueberblenden(float anteil_alt)
{
    /* nach gz_ende: das gemerkte Bild mit Deckkraft darüber - die Befehlsliste des neuen Bildes bleibt erhalten */
    if (!G.alt_da || anteil_alt <= 0) return;
    int en0 = G.en, sn0 = G.sn, c[4] = { G.cx0, G.cy0, G.cx1, G.cy1 };
    G.cx0 = 0; G.cy0 = 0; G.cx1 = 1 << 30; G.cy1 = 1 << 30; G.neuer_stapel = true;
    eintrag *e = neu(K_ALT, 0, 0, 0, (float)G.lw, (float)G.lh); if (e) e->c0[3] = anteil_alt > 1 ? 1 : anteil_alt;
    glBindFramebuffer(GL_FRAMEBUFFER, ziel_fb()); glViewport(0, 0, G.zw, G.zh);
    flaeche_fertig();
    stapel_zeichnen(sn0);
    G.en = en0; G.sn = sn0; G.cx0 = c[0]; G.cy0 = c[1]; G.cx1 = c[2]; G.cy1 = c[3];
}
void gz_alt_merken(void)
{
    /* 2.0: das zuletzt gezeichnete Bild wird zum "alten", gezeichnet wird ab jetzt in die andere Fläche */
    if (G.direkt) {   /* direkt auf den Bildschirm: das alte Bild aus der noch vorhandenen Befehlsliste des letzten Bildes in die eigene Fläche zeichnen */
        if (G.en <= 0) { G.alt_da = false; return; }
        G.alt_tex = 0;   /* nicht aus der Fläche lesen, in die gerade gezeichnet wird */
        glBindFramebuffer(GL_FRAMEBUFFER, G.fbo2[0]); glViewport(0, 0, G.zw, G.zh);
        glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT);
        stapel_zeichnen(0);
        flaeche_fertig();
        G.alt_tex = G.fbo_tex[0]; G.alt_da = true;
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        return;
    }
    G.alt_tex = G.fbo_tex[G.fl]; G.fl ^= 1; G.fbo = G.fbo2[G.fl];
    glBindFramebuffer(GL_FRAMEBUFFER, G.fbo);
    G.alt_da = true;
}
void gz_zeigen(int w, int h)
{
    if (G.direkt) return;   /* schon auf dem Bildschirm */
    /* eigene Fläche auf den Bildschirm (Standard-Framebuffer der Größe w x h) - bei gleicher Größe 1:1 */
    /* 2.0 (PS5-Messung 23.12.: glBlitFramebuffer auf den Bildschirm kostete dort rund 0,7 s je Bild): als ein Viereck mit dem Programm
     * zeichnen, das die Fläche als Textur liest - der schnelle Weg des Chips */
    eintrag e; memset(&e, 0, sizeof e);
    e.quad[2] = (float)G.lw; e.quad[3] = (float)G.lh; e.p[0] = (float)K_ALT; e.c0[3] = 1;
    glBindFramebuffer(GL_FRAMEBUFFER, 0); glViewport(0, 0, w, h);
    glUseProgram(G.prog); glBindVertexArray(G.vao);
    glUniform2f(G.u_log, (float)G.lw, (float)G.lh); glUniform1f(G.u_s, (float)w / (float)G.lw); glUniform2f(G.u_ziel, (float)w, (float)h);
    G.vbo1_i = (G.vbo1_i + 1) & 3; G.vbo1 = G.vbo1s[G.vbo1_i];
    glBindBuffer(GL_ARRAY_BUFFER, G.vbo1); glBufferData(GL_ARRAY_BUFFER, sizeof e, &e, GL_STREAM_DRAW);
    for (unsigned i = 0; i < ATTR; i++) glVertexAttribPointer(i, 4, GL_FLOAT, GL_FALSE, sizeof(eintrag), (const void *)(i * 4 * sizeof(float)));
    glActiveTexture(GL_TEXTURE4); glBindTexture(GL_TEXTURE_2D, G.fbo_tex[G.fl]);
    glDisable(GL_BLEND); glDisable(GL_SCISSOR_TEST);
    flaeche_fertig();
    glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, 1);
    glEnable(GL_BLEND);
    glBindFramebuffer(GL_FRAMEBUFFER, G.fbo);
}
bool gz_lesen(unsigned char *rgba, int *w, int *h)
{
    glBindFramebuffer(GL_READ_FRAMEBUFFER, G.fbo); glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, G.zw, G.zh, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    /* der Chip liefert die unterste Zeile zuerst */
    size_t z = (size_t)G.zw * 4; unsigned char *t = malloc(z); if (!t) return false;
    for (int y = 0; y < G.zh / 2; y++) { memcpy(t, rgba + y * z, z); memcpy(rgba + y * z, rgba + (size_t)(G.zh - 1 - y) * z, z); memcpy(rgba + (size_t)(G.zh - 1 - y) * z, t, z); }
    free(t); if (w) *w = G.zw; if (h) *h = G.zh;
    return glGetError() == GL_NO_ERROR;
}
#ifdef TV_TEST   /* an der Konsole wird direkt auf den Bildschirm gezeichnet (gz_direkt) */
bool gz_test_lesen(unsigned char *rgba, int *w, int *h)
{
    GLuint f = G.fbo; if (G.direkt) G.fbo = 0;   /* die Fläche, die gleich gezeigt wird (vor eglSwapBuffers) */
    glFinish(); bool ok = gz_lesen(rgba, w, h); G.fbo = f; glBindFramebuffer(GL_FRAMEBUFFER, ziel_fb()); return ok;
}
#endif

/* ------------------------------------------------------------------ 2.0: Spielbild im Hintergrund (wie der PS5-Startbildschirm) */
#include <time.h>
static double kunst_jetzt(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
#define K_UW (480)
#define K_UH (270)
#define KUNST_DAUER 0.35   /* Sekunden für ein volles Überblenden */
static void k_pass(GLuint quelle, GLuint ziel, int modus, float sx, float sy, float faktor)
{
    glBindFramebuffer(GL_FRAMEBUFFER, G.k_fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, ziel, 0);
    glViewport(0, 0, K_UW, K_UH);
    glUniform1i(G.p2_modus, modus); glUniform2f(G.p2_schritt, sx, sy); glUniform1f(G.p2_faktor, faktor);
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, quelle);
    flaeche_fertig();
    glDrawArrays(GL_TRIANGLES, 0, 3);
}
/* die unscharfe Fassung (480 x 270) wie unscharf_bauen in stil_11.h: Mittel über die Fläche, dreimal Kastenfilter Radius 4, etwas heller (im Shader) */
static GLuint kunst_unscharf(GLuint t, int w, int h)
{
    GLuint u = tex_neu(K_UW, K_UH, GL_RGBA8, GL_RGBA, NULL, false);
    for (int i = 0; i < 2; i++) if (!G.k_tmp[i]) G.k_tmp[i] = tex_neu(K_UW, K_UH, GL_RGBA8, GL_RGBA, NULL, false);
    glUseProgram(G.p2); glBindVertexArray(G.vao2); glDisable(GL_BLEND); glDisable(GL_SCISSOR_TEST);
    /* 4 x 4 Proben, jede (linear) schon ein Mittel aus 2 x 2 -> deckt bei 3840 Breite die 8 x 8 Bildpunkte je Zielpunkt ab */
    float sx = (float)w / K_UW / 4.f / (float)w, sy = (float)h / K_UH / 4.f / (float)h;
    k_pass(t, G.k_tmp[0], 0, sx, sy, 1.f);
    GLuint a = G.k_tmp[0], b = G.k_tmp[1];
    for (int d = 0; d < 3; d++) { k_pass(a, b, 1, 0, 0, 1.f); k_pass(b, d == 2 ? u : a, 2, 0, 0, 1.f); }
    glEnable(GL_BLEND); glBindFramebuffer(GL_FRAMEBUFFER, G.direkt ? 0 : G.fbo);
    return u;
}
static int kunst_platz(const char *id) { for (int i = 0; i < 2; i++) if (G.ku[i].t && !strcmp(G.ku[i].id, id)) return i; return -1; }
bool gz_kunst_da(const char *id) { return id && kunst_platz(id) >= 0; }
void gz_kunst_zeigen(const char *id)
{
    int p = id ? kunst_platz(id) : -1;
    for (int i = 0; i < 2; i++) G.ku[i].ziel = i == p ? 1.f : 0.f;
}
/* Bild aufnehmen: DDS (BC7, wie Sony es unter /user/appmeta/<Kennung>/pic0.dds ablegt) oder RGBA w x h. false = unbrauchbar */
bool gz_kunst_neu(const char *id, const unsigned char *d, size_t n, int rgba_w, int rgba_h)
{
    if (!id || !d || strlen(id) >= sizeof G.ku[0].id) return false;
    int w = rgba_w, h = rgba_h; GLenum fmt = 0; const unsigned char *daten = d; size_t dn = n;
    if (n >= 148 && !memcmp(d, "DDS ", 4)) {
        uint32_t hh, ww; memcpy(&hh, d + 12, 4); memcpy(&ww, d + 16, 4); w = (int)ww; h = (int)hh;
        if (!memcmp(d + 84, "DX10", 4)) { uint32_t dx; memcpy(&dx, d + 128, 4); if (dx == 98 || dx == 99) fmt = GL_COMPRESSED_RGBA_BPTC_UNORM; daten = d + 148; dn = n - 148; }
        if (!fmt || w < 64 || h < 64 || w > 8192 || h > 8192) return false;
        size_t soll = (size_t)((w + 3) / 4) * (size_t)((h + 3) / 4) * 16; if (dn < soll) return false; dn = soll;
    } else if (w < 64 || h < 64 || w > 8192 || h > 8192 || n < (size_t)w * h * 4) return false;
    /* den Platz nehmen, der gerade weniger zu sehen ist */
    int p = G.ku[0].w <= G.ku[1].w ? 0 : 1;
    if (G.ku[p].t) { glDeleteTextures(1, &G.ku[p].t); glDeleteTextures(1, &G.ku[p].u); G.ku[p].t = G.ku[p].u = 0; }
    while (glGetError() != GL_NO_ERROR) { }
    GLuint t; glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D, t);
    if (fmt) glCompressedTexImage2D(GL_TEXTURE_2D, 0, fmt, w, h, 0, (GLsizei)dn, daten);
    else { glPixelStorei(GL_UNPACK_ALIGNMENT, 1); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, daten); }
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    if (glGetError() != GL_NO_ERROR) { glDeleteTextures(1, &t); snprintf(G.fehler, sizeof G.fehler, "Spielbild: Format %s nicht angenommen", fmt ? "BC7" : "RGBA"); return false; }
    G.ku[p].t = t; G.ku[p].u = kunst_unscharf(t, w, h); G.ku[p].w = 0; G.ku[p].ziel = 0;
    snprintf(G.ku[p].id, sizeof G.ku[p].id, "%s", id);
    return true;
}
/* NEU 2.0 (27.12.2026, Messung .43: 27 Spielbilder je 33 ms im Zeichen-Faden - bei jedem Wechsel der Markierung blieb die Anzeige zwei Bilder
 * lang stehen; in 1.9 dauerte kein Bild der TV-App über 39 ms): in Streifen hochladen, das Unscharfe erst im Bild danach */
static struct { char id[16]; GLuint t; int w, h, y; } KT;
void gz_kunst_abbrechen(void) { if (KT.t) glDeleteTextures(1, &KT.t); memset(&KT, 0, sizeof KT); }
bool gz_kunst_anfangen(const char *id, int w, int h)
{
    gz_kunst_abbrechen();
    if (!id || strlen(id) >= sizeof KT.id || w < 64 || h < 64 || w > 8192 || h > 8192) return false;
    while (glGetError() != GL_NO_ERROR) { }
    KT.t = tex_neu(w, h, GL_RGBA8, GL_RGBA, NULL, false);
    if (glGetError() != GL_NO_ERROR) { gz_kunst_abbrechen(); snprintf(G.fehler, sizeof G.fehler, "Spielbild: keine Textur %dx%d", w, h); return false; }
    snprintf(KT.id, sizeof KT.id, "%s", id); KT.w = w; KT.h = h; KT.y = 0;
    return true;
}
int gz_kunst_weiter(const unsigned char *rgba, float ms)
{
    if (!KT.t || !rgba) return -1;
    if (KT.y < KT.h) {
        double t0 = kunst_jetzt();
        glBindTexture(GL_TEXTURE_2D, KT.t); glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        do {
            int z = KT.h - KT.y > 60 ? 60 : KT.h - KT.y;
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, KT.y, KT.w, z, GL_RGBA, GL_UNSIGNED_BYTE, rgba + (size_t)KT.y * (size_t)KT.w * 4);
            KT.y += z;
        } while (KT.y < KT.h && (kunst_jetzt() - t0) * 1000.0 < ms);
        if (glGetError() != GL_NO_ERROR) { gz_kunst_abbrechen(); snprintf(G.fehler, sizeof G.fehler, "Spielbild: Streifen nicht angenommen"); return -1; }
        return 0;
    }
    int p = G.ku[0].w <= G.ku[1].w ? 0 : 1;   /* den Platz nehmen, der gerade weniger zu sehen ist (wie gz_kunst_neu) */
    if (G.ku[p].t) { glDeleteTextures(1, &G.ku[p].t); glDeleteTextures(1, &G.ku[p].u); }
    G.ku[p].t = KT.t; G.ku[p].u = kunst_unscharf(KT.t, KT.w, KT.h); G.ku[p].w = 0; G.ku[p].ziel = 0;
    memcpy(G.ku[p].id, KT.id, sizeof G.ku[p].id); memset(&KT, 0, sizeof KT);
    return 1;
}
/* einmal je Bild (gz_beginn): Anteile in Richtung Ziel bewegen. true = es bewegt sich noch (weiter zeichnen) */
bool gz_kunst_schritt(void)
{
    double j = kunst_jetzt(), dt = G.k_zeit > 0 ? j - G.k_zeit : 0; G.k_zeit = j;
    if (dt > 0.1) dt = 0.1;
    bool bewegt = false; float st = (float)(dt / KUNST_DAUER);
    for (int i = 0; i < 2; i++) {
        float *w = &G.ku[i].w, z = G.ku[i].t ? G.ku[i].ziel : 0.f;
        if (*w < z) { *w += st; if (*w > z) *w = z; } else if (*w > z) { *w -= st; if (*w < z) *w = z; }
        if (*w != z) bewegt = true;
    }
    float sum = G.ku[0].w + G.ku[1].w; if (sum > 1.f) { G.ku[0].w /= sum; G.ku[1].w /= sum; }
    return bewegt;
}
bool gz_kunst_bewegt(void) { for (int i = 0; i < 2; i++) if (G.ku[i].w != (G.ku[i].t ? G.ku[i].ziel : 0.f)) return true; return false; }
