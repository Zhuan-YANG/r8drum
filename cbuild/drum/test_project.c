/* Projects on a card that can lose power, be pulled out, be exchanged and be used by a computer (run on a computer by test.sh). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
#include "project.h"
#include "kit.h"
static int fails;
#define CHECK(name, c) do { int ok_ = (c); printf("%s %s\n", ok_ ? "PASS" : "FAIL", name); if (!ok_) fails++; } while (0)
static pattern_t P[64], C[64], blank, Q[64], D[64]; static u32 work[PJ_WORK / 4]; static u32 ms; static pj_state_t S;

#include "test_card.h"
static void boot(void) { pending = 0; dead = 0; cut = -1; memset(&S, 0, sizeof S); S.bpm10 = 1280; for (int i = 0; i < 64; i++) P[i] = C[i] = blank; pj_init(P, 64, C, &blank, work); }
static void run(int t) { for (int e = (int)ms + t; (int)ms < e; ms++) pj_service(ms, S.cur, &S); }
static u32 clk(void) { return ms++; }
static void edit(int p) { step_t *st = &P[p].trk[rnd() % 8].step[rnd() % 64]; if (rnd() % 4 == 0 && step_on(st)) step_clear(st); else step_add(st, (int)(rnd() % 49) - 24, 1 + rnd() % 127, (int)(rnd() % 255) - 127, rnd() % 20); if (rnd() % 3 == 0) st->lock[rnd() % 48] = (u16)(rnd() & 16383); }
static int same(const pattern_t *a, const pattern_t *b) { return !memcmp(a, b, sizeof *a); }
static u32 tcrc(const u8 *b, u32 n) { u32 c = ~0u; while (n--) { c ^= *b++; for (int k = 0; k < 8; k++) c = c >> 1 ^ (0xEDB88320u & -(c & 1)); } return ~c; }
static void shorten(u8 *head, u8 *data, u32 n)           /* a saved thing as a version would have written it that knew only its first n bytes */
{
    u32 *h = (u32 *)head; h[6] = n; h[7] = tcrc(data, n); for (u32 i = n; i < 1024; i++) data[i] = (u8)rnd(); h[127] = tcrc(head, 508);
}
static void old_state(file_t *f)                       /* the state on the card as a version before milestone 6 wrote it: 40 bytes */
{
    for (int side = 0; side < 2; side++) {
        u8 *h = f->b + (128 + side * 16384) * 512; u32 *w = (u32 *)h;
        if (w[0] != 0x50443852u || w[4] != 0 || !w[6]) continue;
        w[6] = 40; w[7] = tcrc(h + 512, 40); w[127] = tcrc(h, 508);
    }
}
static void new_state(file_t *f, u32 more)              /* the state as a later version with more fields would write it */
{
    for (int side = 0; side < 2; side++) {
        u8 *h = f->b + (128 + side * 16384) * 512; u32 *w = (u32 *)h;
        if (w[0] != 0x50443852u || w[4] != 0 || !w[6]) continue;
        memset(h + 512 + w[6], 0x5A, more); w[6] += more; w[7] = tcrc(h + 512, w[6]); w[127] = tcrc(h, 508);
    }
}

int main(void)
{
    setvbuf(stdout, 0, _IOLBF, 0); char n[PJ_NAME]; int ok, p;
    pattern_clear(&blank); kit_tracks(&blank); boot();
    edit(0); run(10000); CHECK("no project: nothing is written, and the display says so", nf == 0 && pj_status() == PJ_NONE && pj_last(n) == PJ_NOFILE);
    for (int i = 0; i < 20; i++) edit(3); pj_checkpoint(3); edit(3); S.mute = 5; memcpy(Q, P, sizeof P);
    CHECK("a first project gets the name INIT", pj_next_name(n) == PJ_OK && !strcmp(n, "INIT") && pj_create(n, &S, 0) == PJ_OK && pj_status() == PJ_DIRTY); run(3000); CHECK("and then holds what was in memory", pj_status() == PJ_SAVED);
    boot(); CHECK("after a restart it is found and loaded", pj_last(n) == PJ_OK && !strcmp(n, "INIT") && pj_open(n, &S, 0) == PJ_OK && !memcmp(P, Q, sizeof P) && !same(&C[3], &blank) && S.mute == 5 && S.bpm10 == 1280); run(9000);

    S.cur = 7; long w0 = writes; run(500); edit(7); run(600); long w1 = writes; run(2500); CHECK("a change is saved a second or two after the last one", writes > w0 && pj_status() == PJ_SAVED && w1 < writes); Q[7] = P[7];
    w0 = writes; run(20000); CHECK("nothing is written while nothing changes", writes == w0 || writes < w0 + (int)((sizeof S + 511) / 512) + 6);          /* the state, opened anew: its blocks and a header */
    w0 = writes; for (int i = 0; i < 12000; i += 20) { edit(7); run(20); } long per = (writes - w0) / 123; printf("  12 s of constant changes: written about %ld times\n", per); CHECK("constant changes are saved every few seconds", per >= 2 && per <= 4); run(3000);
    { step_t a = P[7].trk[0].step[5], b = P[7].trk[0].step[6]; step_add(&P[7].trk[0].step[5], 1, 2, 3, 4); run(3000); a = P[7].trk[0].step[5]; b = P[7].trk[0].step[6]; P[7].trk[0].step[5] = b; P[7].trk[0].step[6] = a; w0 = writes; run(3000); CHECK("exchanging two steps counts as a change", writes - w0 >= 123 && pj_status() == PJ_SAVED); }
    edit(7); S.cur = 8; run(150); memcpy(Q, P, sizeof P); boot(); pj_last(n); pj_open(n, &S, 0); CHECK("going to another pattern saves the one before at once", same(&P[7], &Q[7]));
    run(9000); edit(S.cur); S.bpm10 = 999; memcpy(Q, P, sizeof P); p = S.cur; CHECK("switching off: everything in one go", pj_flush(S.cur, &S, clk) == PJ_OK); boot(); pj_last(n); pj_open(n, &S, 0); CHECK("and all of it is there", !memcmp(P, Q, sizeof P) && S.bpm10 == 999 && S.cur == p);

    /* ---- milestone 6: sample names and songs in the state, and a state from before them */
    strcpy(S.smp[9], "KICKS/BD 909.WAV"); S.song[2].n = 3; S.song[2].loop = 1; S.song[2].row[1].pat = 17; S.song[2].row[1].times = 4; S.song[2].row[1].mute = 0x81; S.bpm10 = 1111;
    pj_flush(S.cur, &S, clk); boot(); pj_last(n); pj_open(n, &S, 0);
    CHECK("sample names and songs are kept with the project", !strcmp(S.smp[9], "KICKS/BD 909.WAV") && S.song[2].n == 3 && S.song[2].loop == 1 && S.song[2].row[1].pat == 17 && S.song[2].row[1].times == 4 && S.song[2].row[1].mute == 0x81);
    pj_flush(S.cur, &S, clk); old_state(&F[0]); boot(); pj_last(n); pj_open(n, &S, 0);
    CHECK("a state saved before them is read, and what it lacks is empty", S.bpm10 == 1111 && !S.smp[9][0] && !S.song[2].n);
    run(6000); boot(); pj_last(n); pj_open(n, &S, 0); CHECK("and is written in the new size afterwards", S.bpm10 == 1111 && pj_status() != PJ_ERROR);
    ((u32 *)S.map)[5] = 0x12345678u; pj_flush(S.cur, &S, clk); new_state(&F[0], 1024); boot(); pj_last(n); memset(&S, 0, sizeof S); ok = pj_open(n, &S, 0) == PJ_OK;
    CHECK("a longer state from a newer version is read as far as this version knows it", ok && S.bpm10 == 1111 && ((u32 *)S.map)[5] == 0x12345678u);
    run(6000); boot(); pj_last(n); pj_open(n, &S, 0); CHECK("and is written in this version's size afterwards", S.bpm10 == 1111 && ((u32 *)S.map)[5] == 0x12345678u && pj_status() != PJ_ERROR);

    /* ---- checkpoints and undo */
    S.cur = 2; run(6000); for (int i = 0; i < 9; i++) edit(2); pattern_t good = P[2]; pj_checkpoint(2); for (int i = 0; i < 9; i++) edit(2); pattern_t bad = P[2]; ok = pj_back(2) && same(&P[2], &good); ok &= pj_undo(&p) == 1 && p == 2 && same(&P[2], &bad); ok &= pj_undo(&p) == 1 && same(&P[2], &good); CHECK("back to the checkpoint, undo, and again", ok); CHECK("no checkpoint, no way back", !pj_back(60));
    for (int i = 0; i < 9; i++) edit(2); pj_checkpoint(2); CHECK("a checkpoint made by mistake can be taken back too", pj_undo(&p) == 2 && pj_back(2) && same(&P[2], &good));
    pj_checkpoint(50); run(1500); pj_undo(&p); run(1500); memcpy(Q, P, sizeof P); pj_flush(S.cur, &S, clk); boot(); pj_last(n); pj_open(n, &S, 0); CHECK("checkpoints survive a restart, and one that was taken back does not return", pj_back(2) && same(&P[2], &good) && !pj_back(50));

    {   /* what is heard (SPEC.md 3.7): track 4 plays its line from pattern 6 */
        static pattern_t g2, g5, b2, b5; u8 src[DM_TRACKS] = { 0, 0, 0, 6 }; int q;
        for (int i = 0; i < 9; i++) { edit(2); edit(5); } g2 = P[2]; g5 = P[5];
        CHECK("an old state has no sources: every track follows", S.src[3] == 0 && S.rsrc[7][63][7] == 0);
        pj_checkpoint_heard(2, src); ok = pj_ckpt(5) && !memcmp(&pj_ckpt(5)->trk[3], &g5.trk[3], sizeof(track_t));
        step_add(&P[5].trk[3].step[7], 3, 99, 0, 0); step_add(&P[5].trk[0].step[7], 3, 99, 0, 0); edit(2); b2 = P[2]; b5 = P[5];
        ok &= pj_back_heard(2, src) && same(&P[2], &g2) && !memcmp(&P[5].trk[3], &g5.trk[3], sizeof(track_t)) && !memcmp(&P[5].trk[0], &b5.trk[0], sizeof(track_t));
        CHECK("back brings the pattern and the line heard from another one, not that one's other tracks", ok);
        ok = pj_undo(&q) == 1 && q == 2 && same(&P[2], &b2) && same(&P[5], &b5);
        CHECK("undo takes the whole back away", ok);
        pj_forget(); pj_checkpoint_heard(2, src); ok = pj_ckpt(2) && pj_ckpt(5); ok &= pj_undo(&q) == 2 && !pj_ckpt(2) && !pj_ckpt(5);
        CHECK("a checkpoint of what is heard, taken back: none of them had one", ok);
        u8 src2[DM_TRACKS] = { 0, 6, 0, 6 }; pj_checkpoint_heard(2, src2); ok = pj_undo(&q) == 2 && !pj_ckpt(5) && pj_undo(&q) == 2 && pj_ckpt(5) && pj_undo(&q) == 2 && !pj_ckpt(5);
        CHECK("two tracks from one pattern: its checkpoint comes and goes once", ok);
        CHECK("nothing heard has a checkpoint: no way back, and undo is untouched", !pj_back_heard(2, src) && pj_undo(&q) == 2 && pj_ckpt(5));
    }

    /* ---- several projects */
    memcpy(Q, P, sizeof P); pj_flush(S.cur, &S, clk); edit(1); S.cur = 1; run(700); /* a save is under way */ pj_next_name(n); ok = !strcmp(n, "P01") && pj_create(n, &S, 0) == PJ_OK; edit(1); memcpy(D, P, sizeof P); pj_flush(S.cur, &S, clk); boot(); CHECK("saved under a new name, that one is opened next time", ok && pj_last(n) == PJ_OK && !strcmp(n, "P01") && pj_open(n, &S, 0) == PJ_OK && !memcmp(P, D, sizeof P));
    run(6000); CHECK("the old one is as it was, and can be opened again", pj_open("INIT", &S, 0) == PJ_OK && !memcmp(P, Q, sizeof(pattern_t)) && same(&P[2], &Q[2])); run(6000); edit(0); run(3000); memcpy(Q, P, sizeof P); boot(); CHECK("and is then the last one", pj_last(n) == PJ_OK && !strcmp(n, "INIT"));
    pj_open(n, &S, 0); run(6000); CHECK("a project that does not exist leaves the open one alone", pj_open("NIX", &S, 0) == PJ_NOFILE && !strcmp(pj_name(), "INIT")); S.cur = 0; edit(0); Q[0] = P[0]; run(4000); ok = pj_status() == PJ_SAVED; boot(); pj_open("INIT", &S, 0); CHECK("which goes on being saved", ok && same(&P[0], &Q[0]));

    /* ---- the state has grown since: a file from before the MIDI map */
    { pj_flush(S.cur, &S, clk); run(2000); memset(S.map, 0x55, sizeof S.map); S.bpm10 = 1234; pj_flush(S.cur, &S, clk); run(6000); boot(); pj_open("INIT", &S, 0); ok = S.bpm10 == 1234; for (u32 i = 0; i < sizeof S.map; i++) ok &= ((u8 *)S.map)[i] == 0x55; CHECK("the MIDI map is kept with the project", ok);
      u32 old = (u32)offsetof(pj_state_t, map); int cut_ = 0; run(6000);
      for (int s = 0; s < 2; s++) { u8 *h = F[0].b + (128 + 16384 * s) * 512; if (((u32 *)h)[6] == sizeof S) { shorten(h, h + 512, old); cut_++; } }
      boot(); ok = pj_open("INIT", &S, 0) == PJ_OK && S.bpm10 == 1234 && !strcmp(pj_name(), "INIT"); for (u32 i = 0; i < sizeof S.map; i++) ok &= !((u8 *)S.map)[i]; CHECK("a state from an older version is read, and what it did not have is 0", ok && cut_ == 2);
      run(9000); boot(); ok = pj_open("INIT", &S, 0) == PJ_OK && S.bpm10 == 1234; CHECK("and is then written in the new length", ok); run(6000); Q[0] = P[0]; }

    /* ---- card out, another card, a computer */
    S.cur = 0; run(6000); present = 0; edit(0); Q[0] = P[0]; run(8000); ok = pj_status() != PJ_SAVED; present = 1; run(8000); CHECK("the card was out for a while: saved when it is back", ok && pj_status() == PJ_SAVED);
    run(3000); present = 0; edit(0); run(3000); ok = pj_status() == PJ_ERROR || pj_status() == PJ_DIRTY; { file_t keep = F[0]; u8 *x = malloc((size_t)F[1].n * 512); memcpy(x, F[1].b, (size_t)F[1].n * 512); F[0].b = malloc((size_t)keep.n * 512); memcpy(F[0].b, F[1].b, (size_t)F[1].n * 512); present = 1; w0 = writes; run(20000); CHECK("another card with a project of the same name is left alone", ok && writes == w0 && !memcmp(F[0].b, x, (size_t)F[1].n * 512) && pj_status() == PJ_ERROR); free(F[0].b); F[0] = keep; free(x); run(8000); CHECK("the right card again: saved", pj_status() == PJ_SAVED); }
    run(3000); host = 1; edit(0); edit(0); edit(0); w0 = writes; run(9000); ok = writes == w0 && strays == 0 && pj_status() == PJ_DIRTY; host = 0; pj_moved(); run(3000); CHECK("nothing is written while a computer has the card, all of it afterwards", ok && pj_status() == PJ_SAVED);
    host = 1; edit(0); run(5000); ok = strays == 0; host = 0; { file_t g = F[0]; F[0].name[0] = 'X'; pj_moved(); w0 = writes; run(12000); CHECK("a file that the computer took away is not written to", ok && writes == w0 && pj_status() == PJ_ERROR); F[0] = g; run(8000); }

    /* ---- power cuts: whatever is being written, every pattern afterwards is whole, and no older than its last confirmed save */
    static pattern_t conf[64], cconf[64]; static pattern_t ver[64][6], cver[4][6]; static int nv[64], ncv[4]; long cuts = 0, lost = 0; ok = 1; boot(); pj_open("INIT", &S, 0); run(8000); memcpy(conf, P, sizeof P); memcpy(cconf, C, sizeof C);
    for (int round = 0; round < 1500 && ok; round++) {
        for (int i = 0; i < 64; i++) nv[i] = 0; for (int i = 0; i < 4; i++) ncv[i] = 0;
        cut = writes + (long)(rnd() % 500); int steps = 1 + (int)(rnd() % 4);
        for (int k = 0; k < steps && !dead; k++) {
            S.cur = (u8)(rnd() % 4); int c = S.cur; edit(c); if (nv[c] < 6) ver[c][nv[c]++] = P[c]; else ver[c][5] = P[c];
            if (rnd() % 4 == 0) { pj_checkpoint(c); if (ncv[c] < 6) cver[c][ncv[c]++] = C[c]; else cver[c][5] = C[c]; }
            run(200 + (int)(rnd() % 3000));
        }
        if (rnd() % 3 == 0) pj_flush(S.cur, &S, clk); program();
        cuts += dead; int was_dead = dead; if (!was_dead) { run(9000); program(); was_dead = dead; cuts += dead; } if (!was_dead && pj_status() == PJ_SAVED) { memcpy(conf, P, sizeof conf); memcpy(cconf, C, sizeof cconf); }
        boot(); if (pj_last(n) != PJ_OK || pj_open("INIT", &S, 0) != PJ_OK) { ok = 0; printf("  round %d: the project is gone\n", round); break; }
        for (int i = 0; i < 64 && ok; i++) { int f = same(&P[i], &conf[i]); lost += f && nv[i]; for (int k = 0; k < nv[i]; k++) f |= same(&P[i], &ver[i][k]); if (!f) { ok = 0; printf("  round %d: pattern %d is neither the saved one nor a newer one\n", round, i); } }
        for (int i = 0; i < 4 && ok; i++) { int f = same(&C[i], &cconf[i]); for (int k = 0; k < ncv[i]; k++) f |= same(&C[i], &cver[i][k]); if (!f) { ok = 0; printf("  round %d: checkpoint %d is wrong\n", round, i); } }
        memcpy(conf, P, sizeof P); memcpy(cconf, C, sizeof C); cut = -1;
    }
    printf("  %ld power cuts, %ld times the last change was lost\n", cuts, lost); CHECK("power cuts at any block: patterns and checkpoints are always whole, the last confirmed save or newer", ok && cuts > 300 && strays == 0);
    /* a cut while a project is being made */
    ok = 1; for (int i = 0; i < 60; i++) { boot(); pj_open("INIT", &S, 0); memcpy(Q, P, sizeof P); pj_flush(S.cur, &S, clk); while (nf > 2) free(F[--nf].b); cut = writes + i % 12; pj_next_name(n); pj_create(n, &S, 0); program(); boot(); ok &= pj_last(n) == PJ_OK && pj_open(n, &S, 0) == PJ_OK && (!strcmp(n, "INIT") || !strcmp(n, "P02")); if (!strcmp(n, "INIT")) ok &= !memcmp(P, Q, sizeof P); } CHECK("a cut while a project is being made leaves the others, and no half one", ok);
    printf("FAILURES: %d\n", fails); return fails != 0;
}
