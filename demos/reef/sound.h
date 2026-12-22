void stopmusic(void) {
    W(PLAY, 0);
    W(V0_GATE, 2);
    W(V1_GATE, 2);
    W(V2_GATE, 2);
    track = -1;
}
void instruments(void) {
    W(MASTER, 245);
    W(SEQ_RESERVE, 8);
    W(SEQ_H, 0);
    W(SEQ_TEMPO, 256);
    for (int i = 0; i < 3; i++) {
        int r = FM_V0_GATE + i * 48;
        fm_write(r + 6, i == 0 ? 54 : 20);
        fm_write(r + 8, 80 + 48 * i);
        fm_write(r + 24, i == 2 ? 2 : 36);
        fm_write(r + 26, i == 2 ? 90 : 700);
        fm_write(r + 28, i == 2 ? 68 : i == 1 ? 1 : 16);
        fm_write(r + 30, i == 2 ? 450 : 3300);
        fm_write(r + 32, i == 2 ? 0 : 440);
        fm_write(r + 34, i == 2 ? 125 : i == 1 ? 44 : 0);
        W(X_INDEX, i * 256 + 2);
        int gain = i == 2 ? 45 : 145;
        W(X_DATA, gain);
        W(X_DATA, gain);
        W(X_DATA, 4096);
        W(X_DATA, i ? 4105 : 8192);
    }
    W(X_INDEX, 13);
    W(X_DATA, 0);
    W(X_DATA, 1);
    W(X_DATA, 425);
    W(X_DATA, 3);
    W(V0_FX_BASE, 0xe000);
    W(V0_FX_PARAMS, 0x4010);
    W(V0_FX_MIX, 42);
    W(V0_FX, 3);
    W(X_INDEX, 0x109);
    W(X_DATA, 2800);
    W(X_DATA, 0);
    W(X_DATA, 240);
    W(X_DATA, 45);
    W(PROGRAM_ID, 8);
    W(PROGRAM_CMD, 4);
    W(V3_PAN, 128);
    W(V3_RELEASE, 140);
    W(V3_ATTACK, 8);
    W(V3_FILTER, 0);
}
void audio(void) {
    int song = mode == PORT                             ? 2
               : mode == SINK                           ? 4
               : mode == WIN || mode == END             ? 3
               : mode != TITLE && level && hp > 0 && ai ? 1
                                                        : 0;
    if (mode <= NEW)
        song = 0;
    if (muted || mode == ERROR)
        song = -1;
    if (track != song) {
        stopmusic();
        if (song >= 0) {
            track = song;
            W(SEQ, meta[480 + song]);
            W(PLAY, 1);
        }
    }
    W(MASTER, mode == PAUSE ? 70 : 245);
    if (soundtime)
        soundtime--;
    if (quiet) {
        W(V3_GATE, 2);
    } else if (cue) {
        int i = 496 + cue * 4;
        W(V3_GATE, 2);
        W(V3_DECAY, 0);
        W(V3_SUSTAIN, 2047);
        // Invalidate the old range before changing either half. Clover checks
        // even inactive PCM ranges for overlap with the chorus every sample.
        W(V3_END_H, 0);
        W(V3_END, 0);
        W(V3_START, meta[i]);
        W(V3_START_H, meta[i + 1]);
        W(V3_END, meta[i + 2]);
        W(V3_END_H, meta[i + 3]);
        W(V3_RATE, 1365);
        W(V3_GATE, 21);
        soundtime = 90;
    } else if (sfx && !soundtime) {
        W(V3_WAVES, sfx == 1 ? 68 : 1);
        W(V3_DECAY, sfx == 1 ? 1750 : 3000);
        W(V3_SUSTAIN, 0);
        W(V3_FREQ_A, sfx * 3260);
        W(V3_GATE, 1);
        soundtime = 6;
    }
    cue = sfx = 0;
}
