/* One immutable job on the pipe, one higher-priority pending replacement.
 * Core 0 owns all live audio registers. Core 1 only produces DRAM samples. */
// 32 columns less the left margin and "DIRECTOR: ". Send exactly what fits.
char line[22], job[22];
int jobPitch, jobId, busy, discard, priority, caption, quiet, voiceOff, fxOff, fxTime, fxRank;
int pending, dma, slot, stale, spoken, speechError;
U length;
// One pursuit job every eight frames. AI reads only this immutable snapshot.
int senseX[4], senseY[4], pursue[4], seek[4], wanted[4], rise[4];
int senseBusy, senseDue, senseReady, senseMiss, epoch, senseTag;
void think(void) {
    for (int i = 0; i < 4; i++) {
        int d = senseX[i], k = senseY[i];
        pursue[i] = (absval(d) < 108 && absval(d) > 24) ? (d > 0 ? 1 : -1) : 0;
        seek[i] = clamp(k / 3, -18, 18);
    }
}
void sense(void) {
    if (senseDue && !--senseDue) {
        if (senseReady && epoch == senseTag) {
            for (int i = 0; i < 4; i++) {
                wanted[i] = pursue[i];
                rise[i] = seek[i];
            }
        } else
            senseMiss++;
    }
    if (!(frames & 7) && !senseBusy && !senseDue) {
        for (int i = 0; i < 4; i++) {
            senseX[i] = x - ex[i];
            senseY[i] = y - 13 - ey[i];
        }
        senseBusy = 1;
        senseReady = 0;
        senseTag = epoch;
        senseDue = 7;
        fm_send(16384);
    }
}
void fm_worker(void) {
    for (;;) {
        int token = fm_recv();
        if (token == 16384)
            think();
        else
            length = fs_render(job, jobPitch);
        fm_send(token);
    }
}
void sound(int rank) {
    if (fxOff || (fxTime && rank < fxRank))
        return;
    fxTime = rank * 2;
    fxRank = rank;
    W(X_INDEX, 514);
    W(X_DATA, rank == 1 ? 65 : rank == 2 ? 100 : 148);
    W(X_DATA, rank == 1 ? 40 : rank == 2 ? 58 : 145);
    W(V2_DECAY, rank * 584);
    W(V2_FILTER, rank == 1 ? 220 : rank == 2 ? 130 : 56);
    W(V2_MIX, rank == 1 ? 140 : rank == 2 ? 48 : 240);
    W(V2_FREQ_A, rank == 1 ? 13500 : rank == 2 ? 6800 : 940);
    W(V2_GATE, 1);
}
// Slots 0..3 hold the game patches, 4..7 the title, then three per sector.
// The sequencer addresses bass and percussion directly. Its logical lead
// can use only voice 3, and only between speech jobs. Voice 2 stays live.
int musicOff, menuPlaying, leadOn, backing;
void released(int mask) {
    // GATE writes are consumed on a sample edge, even from a rest.
    U edge = GET(SAMPLES);
    while (GET(SAMPLES) == edge) {
    }
    while (GET(SEQ_ACTIVE) & mask) {
    }
}
void recall(int voice, int patch) {
    W(PROGRAM_ID, patch);
    W(PROGRAM_CMD, voice);
}
void startScore(int n) {
    W(SEQ, scores[n]);
    W(SEQ_H, 1);
    W(SEQ_TEMPO, 256);
    W(PLAY, 1);
}
// X_GAIN_A/B follow the 23 patch registers and two pulse widths.
// Fade down over three refreshes for speech and back up over twelve.
void mixBacking(int gain) {
    const U *v = patches + (4 + level * 3) * 41 + 25;
    for (int i = 0; i < 2; i++) {
        W(X_INDEX, i * 256 + 2);
        W(X_DATA, (v[0] * gain) >> 4);
        W(X_DATA, (v[1] * gain) >> 4);
        v += 41;
    }
    backing = gain;
}
void sectorMusic(void) {
    if (musicOff)
        return;
    W(SEQ_RESERVE, 15);
    recall(0, 8 + level * 3);
    recall(1, 9 + level * 3);
    mixBacking(voiceOff ? 16 : 4);
    startScore(level + 1);
}
void speechVoice(void) {
    if (leadOn) {
        W(SEQ_RESERVE, 15);
        W(V3_RELEASE, 48);
        W(V3_GATE, 2);
        released(8);
        recall(3, 3);
        leadOn = 0;
    } else
        W(V3_GATE, 22);
}
void music(int on) {
    if (on == menuPlaying)
        return;
    W(PLAY, 0);
    fxTime = 0;
    for (int i = 0; i < 4; i++) {
        fm_write(FM_V0_RELEASE + i * 48, 48);
        fm_write(FM_V0_GATE + i * 48, i == 3 && on ? 22 : 2);
    }
    released(15);
    W(SEQ_RESERVE, 0);
    for (int i = 0; i < 4; i++)
        recall(i, i + on * 4);
    menuPlaying = on;
    if (on)
        startScore(0);
}
void initSound(void) {
    W(MASTER, 198);
    W(V2_PAN, 128);
    W(V2_WAVES, 0x42);
    W(V2_ATTACK, 7);
    W(V2_SUSTAIN, 0);
    W(V2_RELEASE, 40);
    W(V3_PAN, 128);
    W(V3_RATE, 1486);
    W(V3_ATTACK, 32);
    W(V3_RELEASE, 88);
    W(V3_SUSTAIN, 2000);
    W(V3_FILTER, 230);
    for (int i = 0; i < 4; i++) {
        W(PROGRAM_ID, i);
        W(PROGRAM_CMD, i + 4);
    }
    // Load instruments through a single scratch voice before title playback.
    for (int i = 0; i < sizeof(patches) / sizeof(U) / 41; i++) {
        const U *v = patches + i * 41;
        for (int j = 0; j < 23; j++)
            fm_write(FM_V0_FREQ_A + j * 2, v[j]);
        W(X_INDEX, 0);
        for (int j = 23; j < 41; j++)
            W(X_DATA, v[j]);
        W(PROGRAM_ID, i + 4);
        W(PROGRAM_CMD, 4);
    }
    music(1);
    fm_start_worker();
}
void cancel(void) {
    discard = 1;
    pending = priority = caption = quiet = stale = 0;
    if (!leadOn && !GET(PLAY)) {
        W(V3_GATE, 22);
        return;
    }
    W(PLAY, 0);
    W(V0_RELEASE, 48);
    W(V1_RELEASE, 48);
    W(V0_GATE, 2);
    W(V1_GATE, 2);
    speechVoice();
    released(3);
}
void say(const char *s, int rank) {
    if ((quiet && rank == 1) || (caption && priority > rank))
        return;
    int i = 0;
    while (i < sizeof(line) - 1 && s[i]) {
        line[i] = s[i];
        i++;
    }
    line[i] = 0;
    if (!voiceOff && !speechError)
        speechVoice();
    discard = 1;
    priority = rank;
    quiet = 215;
    caption = 150;
    stale = 0;
    pending = !voiceOff && !speechError;
}
void countdown(int n) {
    say("0 SECONDS.", 4);
    int j = 0;
    if (n >= 10)
        line[j++] = '0' + n / 10;
    line[j++] = '0' + n % 10;
    const char *tail = " SECONDS.";
    int i = 0;
    while (tail[i])
        line[j++] = tail[i++];
    line[j] = 0;
    stale = pending ? n : 0;
}
void audio(void) {
    if (fxTime) {
        if (fxRank == 1)
            W(V2_FREQ_A, fxTime * 4250);
        if (!--fxTime)
            W(V2_GATE, 2);
    }
    if (quiet)
        quiet--;
    if (mode == PLAY && !musicOff && !leadOn && !pending && !busy && !dma &&
        !(GET(SEQ_ACTIVE) & 8)) {
        recall(3, 10 + level * 3);
        leadOn = 1;
        W(SEQ_RESERVE, 7);
    }
    if (mode == PLAY && !musicOff) {
        if (leadOn && backing < 16)
            mixBacking(backing + 1);
        if (!leadOn && backing > 4)
            mixBacking(backing > 8 ? backing - 4 : 4);
    }
    if (caption > 1 || (caption && (leadOn || !(GET(SEQ_ACTIVE) & 8))))
        caption--;
    // Reject a late countdown only before playback. A line already spoken
    // stays readable while the independent clock continues to tick.
    if (stale && stale != seconds) {
        stale = caption = pending = 0;
        discard = 1;
    }
    int response = asm_poll();
    if (response == 16384) {
        senseBusy = 0;
        senseReady = 1;
    }
    if (busy && response == jobId) {
        busy = 0;
        if (!discard && length) {
            slot = !slot;
            W(D3_SRC, 0);
            W(D3_SRC_H, 17);
            W(D3_DST, slot * 32768u);
            W(D3_DST_H, 48);
            W(D3_LEN, length);
            W(D3_LEN_H, 0);
            W(D3_CTRL, 1);
            dma = 1;
        }
    }
    if (dma && !(GET(D3_STATUS) & 1)) {
        dma = 0;
        if (GET(D3_ERR))
            speechError = 1;
        else if (!discard) {
            W(V3_START, slot * 32768u);
            W(V3_START_H, 0);
            W(V3_END, slot * 32768u + length);
            W(V3_END_H, 0);
            W(V3_DRIVE, phase == 2 ? 5 : 1);
            W(V3_CRUSH, phase == 2 ? 2 : 0);
            W(V3_GATE, 21);
            stale = 0;
            spoken++;
        }
    }
    if (!busy && !dma && pending) {
        int i = 0;
        while (line[i]) {
            job[i] = line[i];
            i++;
        }
        job[i] = 0;
        jobPitch = (phase == 2 ? 55 : 65) - level * 2;
        pending = discard = 0;
        busy = 1;
        jobId = (jobId & 255) + 1;
        fm_send(jobId);
    }
}
