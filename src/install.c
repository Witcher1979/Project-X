/* First-run installer: reads the user's WHDLoad archive, checks it is the supported release, and writes
   data/Disk.1 and data/game_1000.bin (the main program, relocated to $1000) into the install folder.
   Nothing from the game is contained in this program. */
#include "install.h"
#include "platform.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define DISK_SIZE 983040u            /* RawDIC images in ProjectXSE_v1.5 */

/* ---------------- LHA (-lh0-, -lh5-, -lh6-, -lh7-) ---------------- */
static int memmem_s(const uint8_t *h, size_t hn, const char *n, size_t nn) {
    for (size_t i = 0; i + nn <= hn; i++) if (!memcmp(h + i, n, nn)) return 1;
    return 0;
}
static uint16_t crc16(const uint8_t *p, size_t n) {
    uint16_t c = 0;
    while (n--) { c ^= *p++; for (int i = 0; i < 8; i++) c = (c & 1) ? (uint16_t)((c >> 1) ^ 0xA001) : (uint16_t)(c >> 1); }
    return c;
}

typedef struct { const uint8_t *d; size_t n, bit; } Bits;
static uint32_t getbits(Bits *b, int k) {
    uint32_t v = 0;
    while (k--) {
        size_t byte = b->bit >> 3;
        uint32_t x = byte < b->n ? b->d[byte] : 0;
        v = (v << 1) | ((x >> (7 - (b->bit & 7))) & 1);
        b->bit++;
    }
    return v;
}
/* canonical Huffman table (codes assigned by increasing length, then symbol) */
typedef struct { int single; int count[17], first[17], offset[17]; int sym[512]; } Huff;
static void huff_build(Huff *h, const uint8_t *len, int n) {
    memset(h, 0, sizeof *h); h->single = -1;
    int k = 0, code = 0;
    for (int L = 1; L <= 16; L++) {
        h->first[L] = code; h->offset[L] = k;
        for (int s = 0; s < n; s++) if (len[s] == L) { h->sym[k++] = s; code++; h->count[L]++; }
        code <<= 1;
    }
}
static int huff_dec(Huff *h, Bits *b) {
    if (h->single >= 0) return h->single;
    int code = 0;
    for (int L = 1; L <= 16; L++) {
        code = (code << 1) | (int)getbits(b, 1);
        int i = code - h->first[L];
        if (i >= 0 && i < h->count[L]) return h->sym[h->offset[L] + i];
    }
    return -1;
}
static int read_pt(Bits *b, Huff *h, int nn, int nbit, int special) {
    uint8_t len[32] = {0};
    int n = (int)getbits(b, nbit);
    if (n == 0) { int c = (int)getbits(b, nbit); memset(h, 0, sizeof *h); h->single = c; return 1; }
    if (n > nn) return 0;
    for (int i = 0; i < n;) {
        int c = (int)getbits(b, 3);
        if (c == 7) while (getbits(b, 1)) { c++; if (c > 16) return 0; }
        len[i++] = (uint8_t)c;
        if (i == special) { int k = (int)getbits(b, 2); while (k-- && i < nn) len[i++] = 0; }
    }
    huff_build(h, len, nn);
    return 1;
}
static int read_c(Bits *b, Huff *c, Huff *pt) {
    uint8_t len[510] = {0};
    int n = (int)getbits(b, 9);
    if (n == 0) { int s = (int)getbits(b, 9); memset(c, 0, sizeof *c); c->single = s; return 1; }
    if (n > 510) return 0;
    for (int i = 0; i < n;) {
        int s = huff_dec(pt, b);
        if (s < 0) return 0;
        if (s <= 2) {
            int k = s == 0 ? 1 : s == 1 ? (int)getbits(b, 4) + 3 : (int)getbits(b, 9) + 20;
            i += k;
        } else len[i++] = (uint8_t)(s - 2);
    }
    huff_build(c, len, 510);
    return 1;
}
static int lh_decode(const uint8_t *src, size_t n, uint8_t *out, size_t size, int np, int pbit) {
    Bits b = {src, n, 0};
    size_t o = 0;
    Huff pt, ch, pp;
    while (o < size) {
        int bs = (int)getbits(&b, 16);
        if (!read_pt(&b, &pt, 19, 5, 3) || !read_c(&b, &ch, &pt) || !read_pt(&b, &pp, np, pbit, -1)) return 0;
        for (int i = 0; i < bs && o < size; i++) {
            int c = huff_dec(&ch, &b);
            if (c < 0) return 0;
            if (c < 256) { out[o++] = (uint8_t)c; continue; }
            int ln = c - 253, j = huff_dec(&pp, &b);
            if (j < 0) return 0;
            if (j) j = (1 << (j - 1)) + (int)getbits(&b, j - 1);
            if ((size_t)j + 1 > o) return 0;
            size_t st = o - (size_t)j - 1;
            for (int k = 0; k < ln && o < size; k++) out[o++] = out[st + k];
        }
        if (b.bit > n * 8 + 64) return 0;
    }
    return 1;
}

/* find and decompress one member (by name, case-insensitive, directory ignored) */
static uint8_t *lha_extract(const uint8_t *a, size_t an, const char *want, size_t *outn, char *err, size_t errn) {
    size_t p = 0;
    while (p + 22 < an && a[p]) {
        int lvl = a[p + 20];
        char method[6]; memcpy(method, a + p + 2, 5); method[5] = 0;
        uint32_t cs = a[p + 7] | a[p + 8] << 8 | a[p + 9] << 16 | (uint32_t)a[p + 10] << 24;
        uint32_t us = a[p + 11] | a[p + 12] << 8 | a[p + 13] << 16 | (uint32_t)a[p + 14] << 24;
        char name[256] = ""; size_t data; uint16_t crc = 0;
        if (lvl == 0 || lvl == 1) {
            int hs = a[p], nl = a[p + 21];
            if (p + 24 + (size_t)nl > an) break;
            memcpy(name, a + p + 22, (size_t)(nl < 255 ? nl : 255)); name[nl < 255 ? nl : 255] = 0;
            crc = (uint16_t)(a[p + 22 + nl] | a[p + 23 + nl] << 8);
            size_t hdr = (size_t)hs + 2;
            if (lvl == 1) {
                for (;;) {                                   /* extended headers count towards cs */
                    if (p + hdr > an) return NULL;
                    uint16_t nx = (uint16_t)(a[p + hdr - 2] | a[p + hdr - 1] << 8);
                    if (!nx) break;
                    if (p + hdr + 1 < an && a[p + hdr] == 1 && nx > 3) {   /* filename extension header */
                        size_t l = nx - 3 < 255 ? nx - 3 : 255; memcpy(name, a + p + hdr + 1, l); name[l] = 0;
                    }
                    cs -= nx; hdr += nx;
                }
            }
            data = p + hdr;
        } else if (lvl == 2) {
            size_t tot = a[p] | a[p + 1] << 8, q = p + 24;
            crc = (uint16_t)(a[p + 21] | a[p + 22] << 8);
            for (;;) {
                if (q + 2 > an) return NULL;
                uint16_t nx = (uint16_t)(a[q] | a[q + 1] << 8);
                if (!nx) break;
                if (a[q + 2] == 1 && nx > 3) { size_t l = nx - 3 < 255 ? nx - 3 : 255; memcpy(name, a + q + 3, l); name[l] = 0; }
                q += nx;
            }
            data = p + tot;
        } else { snprintf(err, errn, "unsupported LHA header level %d", lvl); return NULL; }
        if (data + cs > an) { snprintf(err, errn, "archive is truncated"); return NULL; }
        const char *base = name;
        for (const char *s = name; *s; s++) if (*s == '/' || *s == '\\' || (unsigned char)*s == 0xff) base = s + 1;
        int match = 1;
        for (size_t i = 0;; i++) {
            char x = base[i], y = want[i];
            if (x >= 'A' && x <= 'Z') x = (char)(x + 32); if (y >= 'A' && y <= 'Z') y = (char)(y + 32);
            if (x != y) { match = 0; break; }
            if (!x) break;
        }
        if (match) {
            uint8_t *out = malloc(us ? us : 1);
            int ok;
            if (!strcmp(method, "-lh0-")) { ok = cs == us; if (ok) memcpy(out, a + data, us); }
            else if (!strcmp(method, "-lh5-")) ok = lh_decode(a + data, cs, out, us, 14, 4);
            else if (!strcmp(method, "-lh6-")) ok = lh_decode(a + data, cs, out, us, 16, 5);
            else if (!strcmp(method, "-lh7-")) ok = lh_decode(a + data, cs, out, us, 17, 5);
            else { snprintf(err, errn, "unsupported compression %s", method); free(out); return NULL; }
            if (!ok || crc16(out, us) != crc) { snprintf(err, errn, "%s is damaged (checksum error)", base); free(out); return NULL; }
            *outn = us; return out;
        }
        p = data + cs;
    }
    snprintf(err, errn, "%s was not found in the archive", want);
    return NULL;
}

/* ---------------- relocation of the main program (port of tools/relocate_main.py) ---------------- */
static int write_atomic(const char *path, const uint8_t *d, size_t n) {
    char tmp[1100]; snprintf(tmp, sizeof tmp, "%s.tmp", path);
    FILE *f = ri_fopen(tmp, "wb");
    if (!f) return 0;
    int ok = fwrite(d, 1, n, f) == n;
    ok = (fclose(f) == 0) && ok;
    if (!ok) { ri_remove(tmp); return 0; }
    ri_remove(path);
    return ri_rename(tmp, path) == 0;
}

int ri_installed(void) {
    static const char *need[] = {"data/Disk.1", "data/Disk.2", "data/Disk.3", "data/ProjectXSE.Slave"};
    for (int i = 0; i < 4; i++) { char p[1100]; ri_path(p, sizeof p, need[i]); if (!ri_exists(p)) return 0; }
    return 1;
}

/* Install from the user's WHDLoad archive ProjectXSE_v1.5_0927.lha: the three disk images and the
   installer's slave are unpacked into the install folder after checking that they are the expected release. */
int ri_install(const char *src, char *err, size_t errn) {
    FILE *f = ri_fopen(src, "rb");
    if (!f) { snprintf(err, errn, "cannot open the selected file"); return 0; }
    fseek(f, 0, SEEK_END); long ln = ftell(f); fseek(f, 0, SEEK_SET);
    if (ln <= 0 || ln > 64L * 1024 * 1024) { fclose(f); snprintf(err, errn, "that file is not a WHDLoad archive"); return 0; }
    uint8_t *a = malloc((size_t)ln);
    size_t got = fread(a, 1, (size_t)ln, f); fclose(f);
    if (got != (size_t)ln) { free(a); snprintf(err, errn, "cannot read the selected file"); return 0; }
    if (ln < 24 || a[2] != '-' || a[3] != 'l' || a[6] != '-') {
        free(a); snprintf(err, errn, "that file is not a WHDLoad (.lha) archive"); return 0;
    }
    static const char *names[4] = {"Disk.1", "Disk.2", "Disk.3", "ProjectXSE.Slave"};
    uint8_t *d[4] = {0}; size_t dn[4] = {0};
    for (int i = 0; i < 4; i++) {
        d[i] = lha_extract(a, (size_t)ln, names[i], &dn[i], err, errn);
        if (!d[i]) { free(a); for (int k = 0; k < i; k++) free(d[k]); return 0; }
    }
    free(a);
    int ok = 1;
    for (int i = 0; i < 3; i++) if (dn[i] != DISK_SIZE) ok = 0;
    if (!ok) snprintf(err, errn, "the disk images have an unexpected size - wrong game or version");
    else if (crc16(d[0] + 0x3000, 0xb200) != 0xb89e) { ok = 0; snprintf(err, errn, "this is a different release of the game - this build supports the floppy version installed by ProjectXSE v1.5"); }
    else if (dn[3] < 0x40 || !memmem_s(d[3], dn[3], "WHDLOADS", 8) || !memmem_s(d[3], dn[3], "Project X", 9)) { ok = 0; snprintf(err, errn, "the archive's installer (ProjectXSE.Slave) is missing or not the expected one"); }
    if (ok) {
        char dir[1100]; ri_path(dir, sizeof dir, "data"); ri_mkdir(RI_BASE); ri_mkdir(dir);
        for (int i = 0; i < 4 && ok; i++) { char p[1100], r[64]; snprintf(r, sizeof r, "data/%s", names[i]); ri_path(p, sizeof p, r); ok = write_atomic(p, d[i], dn[i]); }
        if (!ok) snprintf(err, errn, "could not write to the install folder %s", RI_BASE);
    }
    for (int i = 0; i < 4; i++) free(d[i]);
    return ok;
}
