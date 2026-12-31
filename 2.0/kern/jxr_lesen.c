/* JPEG XR (.jxr) lesen - so legt die PS5 HDR-Screenshots und die Vorschaubilder von HDR-Aufnahmen ab (10 Bit je Farbe, "ScreenCapturePQ").
 * NEU 2.0 (da_Chris86 27.12.2026 19:15, F-028). Behälter (TIFF-artig) selbst gelesen, entpackt mit dem Dekoder aus Microsofts jxrlib
 * (BSD-2, fremd/jxrlib; Änderungen dort: LIESMICH.txt). Nur, was die PS5 schreibt: 32 Bit BGR101010 (HDR, PQ) bzw. 24/32 Bit BGR/RGB.
 * Rückgabe: RGBA (mit hole geholt) oder NULL. Eine Datei - alle Baue nehmen kern/ *.c.
 * Geprüft 27.12.2026: gleich wie Windows (Abweichung 1 bis 2 von 255 an vier echten Bildern), 168.000 absichtlich beschädigte Dateien unter ASAN
 * ohne Zugriff daneben und ohne liegen gebliebenen Speicher (test/kern/test_jxr.c, lauf_sauber.sh Teil 5) */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wpragmas"
#pragma GCC diagnostic ignored "-Wunknown-warning-option"
#pragma GCC diagnostic ignored "-Wunknown-pragmas"
#pragma GCC diagnostic ignored "-Wcomment"
#pragma GCC diagnostic ignored "-Wendif-labels"
#pragma GCC diagnostic ignored "-Wextra-tokens"
#pragma GCC diagnostic ignored "-Wparentheses"
#pragma GCC diagnostic ignored "-Wdangling-else"
#pragma GCC diagnostic ignored "-Wunused-value"
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-variable"
#pragma GCC diagnostic ignored "-Wunused-but-set-variable"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#pragma GCC diagnostic ignored "-Wimplicit-fallthrough"
#pragma GCC diagnostic ignored "-Wtype-limits"
#pragma GCC diagnostic ignored "-Wempty-body"
#pragma GCC diagnostic ignored "-Wignored-qualifiers"
#pragma GCC diagnostic ignored "-Wold-style-declaration"
#pragma GCC diagnostic ignored "-Wshift-negative-value"
#undef NDEBUG
#define NDEBUG 1   /* eine beschädigte Datei darf das Programm nie über assert beenden */
#ifndef __ANSI__
#define __ANSI__
#endif
#define DISABLE_PERF_MEASUREMENT
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include "../fremd/jxrlib/sys/image.c"
#include "../fremd/jxrlib/sys/strcodec.c"
#include "../fremd/jxrlib/sys/adapthuff.c"
#include "../fremd/jxrlib/sys/strPredQuant.c"
#include "../fremd/jxrlib/sys/strTransform.c"
#include "../fremd/jxrlib/decode/decode.c"
#include "../fremd/jxrlib/decode/postprocess.c"
#undef LOAD16
#include "../fremd/jxrlib/decode/segdec.c"
#include "../fremd/jxrlib/decode/strInvTransform.c"
#undef mbX
#undef mbY
#undef tileX
#undef tileY
#undef bVertTileBoundary
#undef bHoriTileBoundary
#undef bOneMBLeftVertTB
#undef bOneMBRightVertTB
#undef iPredBefore
#undef iPredAfter
#undef max
#undef min
#include "../fremd/jxrlib/decode/strPredQuantDec.c"
#include "../fremd/jxrlib/decode/strdec.c"
#pragma GCC diagnostic pop
#include "jxr_lesen.h"

typedef struct { const uint8_t *d; size_t n, pos; } jx_strom;
static Bool jx_eos(struct WMPStream *me) { jx_strom *s = me->state.pvObj; return s->pos >= s->n; }
static ERR jx_lies(struct WMPStream *me, void *pv, size_t cb)   /* hinter dem Ende kommen Nullen - nie ein Zugriff daneben */
{
    jx_strom *s = me->state.pvObj; size_t da = s->pos < s->n ? s->n - s->pos : 0, k = cb < da ? cb : da;
    if (k) memcpy(pv, s->d + s->pos, k);
    if (k < cb) memset((uint8_t *)pv + k, 0, cb - k);
    s->pos += cb; return WMP_errSuccess;
}
static ERR jx_schreib(struct WMPStream *me, const void *pv, size_t cb) { (void)me; (void)pv; (void)cb; return WMP_errFail; }
static ERR jx_setz(struct WMPStream *me, size_t p) { ((jx_strom *)me->state.pvObj)->pos = p; return WMP_errSuccess; }
static ERR jx_wo(struct WMPStream *me, size_t *p) { *p = ((jx_strom *)me->state.pvObj)->pos; return WMP_errSuccess; }
static ERR jx_zu(struct WMPStream **me) { (void)me; return WMP_errSuccess; }

static uint32_t le32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static uint32_t le16(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8; }

/* HDR (PQ, BT.2020, bis 10000 Nits) -> normaler Bildschirm: Weiß = 250 Nits, so rechnet auch Sony (Ausgleich über die GTA-VI-Aufnahme der .43, von der
 * es beide Fassungen gibt: Verhältnis 240 bis 260 über alle Helligkeiten); darüber weich auslaufend statt abgeschnitten */
static float JX_PQ[1024]; static unsigned char JX_SRGB[4097]; static bool jx_tafeln_da;
static double jx_hoch(double x, double y)   /* x hoch y (x > 0) - ohne Mathematik-Bibliothek, die Prüfprogramme binden sie nicht ein */
{
    if (!(x > 0)) return 0;
    int k = 0; while (x > 1.5) { x /= 2; k++; } while (x < .75) { x *= 2; k--; }
    double t = (x - 1) / (x + 1), q = t * t, s = 0; for (int i = 39; i >= 1; i -= 2) s = s * q + 1.0 / i;
    double e = y * (2 * t * s + k * 0.69314718055994530942), r = 1; int m = (int)(e / 0.69314718055994530942); e -= m * 0.69314718055994530942;
    for (int i = 20; i >= 1; i--) r = 1 + r * e / i;
    for (; m > 0; m--) r *= 2;
    for (; m < 0; m++) r /= 2;
    return r;
}
static void jx_tafeln(void)
{
    if (jx_tafeln_da) return;
    for (int i = 0; i < 1024; i++) {
        double e = jx_hoch(i / 1023.0, 32.0 / 2523.0), o = e - 3424.0 / 4096.0; if (o < 0) o = 0;
        JX_PQ[i] = (float)(jx_hoch(o / (2413.0 / 128.0 - 2392.0 / 128.0 * e), 16384.0 / 2610.0) * 10000.0 / 250.0);
    }
    for (int i = 0; i <= 4096; i++) { double l = i / 4096.0, s = l <= .0031308 ? 12.92 * l : 1.055 * jx_hoch(l, 1 / 2.4) - .055; JX_SRGB[i] = (unsigned char)(s * 255.0 + .5); }
    jx_tafeln_da = true;
}
static unsigned char jx_sdr(float l)
{
    if (!(l > 0.f)) return 0;
    if (l > .8f) l = 1.f - .04f / (l - .6f);   /* bei .8 glatt anschließend, läuft gegen 1 */
    return JX_SRGB[(int)(l * 4096.f)];
}
unsigned char *jxr_lesen(const unsigned char *d, size_t n, int max_seite, void *(*hole)(size_t), int *pw, int *ph)
{
    static const uint8_t GUID_ANF[15] = { 0x24, 0xC3, 0xDD, 0x6F, 0x03, 0x4E, 0xFE, 0x4B, 0xB1, 0x85, 0x3D, 0x77, 0x76, 0x8D, 0xC9 };
    if (!d || n < 32 || d[0] != 'I' || d[1] != 'I' || d[2] != 0xBC) return NULL;
    size_t ifd = le32(d + 4);
    if (ifd > n - 2) return NULL;
    uint32_t zahl = le16(d + ifd), w = 0, h = 0, ab = 0, lang = 0; int fmt = -1;
    if (zahl == 0 || zahl > 256 || ifd + 2 + (size_t)zahl * 12 > n) return NULL;
    for (uint32_t i = 0; i < zahl; i++) {
        const uint8_t *e = d + ifd + 2 + i * 12; uint32_t t = le16(e), typ = le16(e + 2), v = typ == 3 ? le16(e + 8) : le32(e + 8);
        if (t == 0xBC01) { if (v <= n - 16 && !memcmp(d + v, GUID_ANF, 15)) fmt = d[v + 15]; }
        else if (t == 0xBC80) w = v; else if (t == 0xBC81) h = v; else if (t == 0xBCC0) ab = v; else if (t == 0xBCC1) lang = v;
    }
    /* 0x14 = 32 Bit BGR101010, 0x0C = 24 BGR, 0x0D = 24 RGB, 0x0E = 32 BGR (x), 0x0F = 32 BGRA */
    if (fmt != 0x14 && fmt != 0x0C && fmt != 0x0D && fmt != 0x0E && fmt != 0x0F) return NULL;
    if (w < 8 || h < 8 || w > (uint32_t)max_seite || h > (uint32_t)max_seite || ab >= n || lang < 16) return NULL;
    if (lang > n - ab) return NULL;
    jx_strom st = { d + ab, lang, 0 };
    struct WMPStream ws; memset(&ws, 0, sizeof ws);
    ws.state.pvObj = &st; ws.fMem = FALSE; ws.Close = jx_zu; ws.EOS = jx_eos; ws.Read = jx_lies; ws.Write = jx_schreib; ws.SetPos = jx_setz; ws.GetPos = jx_wo;
    CWMImageInfo ii; CWMIStrCodecParam sc; memset(&ii, 0, sizeof ii); memset(&sc, 0, sizeof sc);
    sc.pWStream = &ws; sc.cbStream = lang; sc.bVerbose = FALSE;
    if (ImageStrDecGetInfo(&ii, &sc) != ICERR_OK) return NULL;
    if (ii.cWidth != w || ii.cHeight != h) return NULL;   /* Behälter und Bildstrom müssen dasselbe sagen */
    /* Prüfung 760 P2-1: nie mehr Abschnitte als Blöcke von 16 Punkten - ein beschädigter Kopf nannte sonst bis 4096 x 4096, das wären 800 MB */
    if (sc.cNumOfSliceMinus1V >= (w + 15) / 16 || sc.cNumOfSliceMinus1H >= (h + 15) / 16) return NULL;
    const bool zehn = fmt == 0x14;
    if (zehn ? ii.bdBitDepth != BD_10 : ii.bdBitDepth != BD_8) return NULL;
    if (sc.uAlphaMode || (sc.cfColorFormat != YUV_444 && sc.cfColorFormat != YUV_422 && sc.cfColorFormat != YUV_420)) return NULL;
    ii.cfColorFormat = CF_RGB; ii.cROILeftX = 0; ii.cROITopY = 0; ii.cROIWidth = w; ii.cROIHeight = h;
    ii.cThumbnailWidth = w; ii.cThumbnailHeight = h; ii.oOrientation = O_NONE; ii.cPostProcStrength = 0; ii.cLeadingPadding = 0; ii.bSkipFlexbits = FALSE; ii.fPaddedUserBuffer = FALSE;
    ii.bRGB = zehn ? FALSE : fmt == 0x0D; ii.cBitsPerUnit = fmt == 0x0C || fmt == 0x0D ? 24 : 32;
    sc.sbSubband = SB_ALL; sc.uAlphaMode = 0;
    size_t bp = ii.cBitsPerUnit / 8, zeile = (((size_t)w + 15) / 16 * 16 * bp + 127) / 128 * 128, hoch = ((size_t)h + 15) / 16 * 16;
    uint8_t *roh = calloc(1, zeile * hoch + 256);
    if (!roh) return NULL;
    CWMImageBufferInfo bi; memset(&bi, 0, sizeof bi); bi.pv = roh; bi.cLine = h; bi.cbStride = zeile;
    CTXSTRCODEC cx = 0; bool ok = false;
    st.pos = 0;
    if (ImageStrDecInit(&ii, &sc, &cx) == ICERR_OK) { ok = ImageStrDecDecode(cx, &bi) == ICERR_OK; ImageStrDecTerm(cx); }
    unsigned char *aus = ok ? hole((size_t)w * h * 4) : NULL;
    if (zehn) jx_tafeln();
    for (uint32_t y = 0; aus && y < h; y++) {
        const uint8_t *q = roh + y * zeile; unsigned char *z = aus + (size_t)y * w * 4;
        for (uint32_t x = 0; x < w; x++, z += 4, q += bp) {
            if (zehn) {   /* BT.2020 -> BT.709 */
                uint32_t v = le32(q); float r = JX_PQ[(v >> 20) & 1023], g = JX_PQ[(v >> 10) & 1023], b = JX_PQ[v & 1023];
                z[0] = jx_sdr(1.6605f * r - .5876f * g - .0728f * b); z[1] = jx_sdr(-.1246f * r + 1.1329f * g - .0083f * b); z[2] = jx_sdr(-.0182f * r - .1006f * g + 1.1187f * b);
            }
            else if (fmt == 0x0D) { z[0] = q[0]; z[1] = q[1]; z[2] = q[2]; }
            else { z[0] = q[2]; z[1] = q[1]; z[2] = q[0]; }
            z[3] = 255;
        }
    }
    free(roh);
    if (aus) { *pw = (int)w; *ph = (int)h; }
    return aus;
}
