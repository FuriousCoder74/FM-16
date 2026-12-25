/* Bounded English text to signed 8-bit PCM. Call only on the producer.
 * fs_render accepts a terminated ASCII string, or @ followed by phone IDs.
 * The first 32 KiB of DRAM bank 17 must be reserved until the upload ends. */
unsigned asm_formant(unsigned, const unsigned *, unsigned, const unsigned char *);
static unsigned fsEnd, fsPitch, fsIndex, fsLast, fsGlide[4];
static int fsUpper(char c) {
    return c >= 'a' && c <= 'z' ? c - 32 : c;
}
static void fsPhone(unsigned c) {
    const unsigned *p = fsTable + ((c & 127) << 2);
    if (fsEnd + p[2] <= 31000) {
        unsigned period = fsPitch + (fsIndex & 3);
        if (!p[3] && fsLast) {
            const unsigned *prev = fsTable + fsLast;
            fsGlide[0] = (p[0] + prev[0]) / 2;
            fsGlide[1] = (p[1] + prev[1]) / 2;
            fsGlide[2] = 128;
            fsGlide[3] = 0;
            fsEnd = asm_formant(fsEnd, fsGlide, period, fsSin);
            fsGlide[0] = p[0];
            fsGlide[1] = p[1];
            fsGlide[2] = p[2] - 128;
            fsEnd = asm_formant(fsEnd, fsGlide, period, fsSin);
        } else
            fsEnd = asm_formant(fsEnd, p, period, fsSin);
        fsLast = p[3] ? 0 : (c & 127) * 4;
        fsIndex++;
    }
}
static void fsEntry(int i) {
    while (fsDict[i] != ';')
        fsPhone(fsDict[i++]);
}
static void fsNumberWord(int n) {
    int i = 0;
    while (n)
        if (fsDict[i++] == ';')
            n--;
    while (fsDict[i++] != '=') {
    }
    fsEntry(i);
}
static void fsNumber(int n) {
    if (n >= 100) {
        fsNumberWord(n / 100);
        fsNumberWord(28);
        n %= 100;
        if (!n)
            return;
    }
    if (n >= 20) {
        fsNumberWord(18 + n / 10);
        n %= 10;
        if (!n)
            return;
    }
    fsNumberWord(n);
}
static void fsWord(const char *s, int len) {
    int i = 0;
    while (fsDict[i]) {
        int j = 0;
        while (j < len && fsDict[i + j] == fsUpper(s[j]))
            j++;
        if (j == len && fsDict[i + j] == '=') {
            fsEntry(i + j + 1);
            return;
        }
        while (fsDict[i++] != ';') {
        }
    }
    for (i = 0; i < len; i++) {
        int a = fsUpper(s[i]), b = i + 1 < len ? fsUpper(s[i + 1]) : 0;
        if (b == 'H' && (a == 'S' || a == 'C' || a == 'T')) {
            if (a == 'C')
                fsPhone('t');
            fsPhone(a == 'T' ? 'T' : 'S');
            i++;
        } else if (a == 'E' && b == 'E') {
            fsPhone('Y');
            i++;
        } else if (a == 'O' && b == 'O') {
            fsPhone('U');
            i++;
        } else if (a == 'X') {
            fsPhone('k');
            fsPhone('s');
        } else if (a == 'C' && (b == 'I' || b == 'E'))
            fsPhone('s');
        else if (a != 'E' || b || len < 3)
            fsPhone(fsABC[a - 'A']);
    }
}
static unsigned fs_render(const char *s, int pitch) {
    int i = 0, raw = s[0] == '@';
    fsEnd = fsIndex = fsLast = 0;
    fsPitch = pitch < 40 ? 40 : pitch > 88 ? 88 : pitch;
    if (raw)
        i++;
    while (i < 127 && s[i] && fsEnd < 30000) {
        int start = i, a = fsUpper(s[i]);
        if (raw) {
            fsPhone(s[i++]);
            continue;
        }
        if (a >= '0' && a <= '9') {
            int n = 0;
            while (i < 127 && s[i] >= '0' && s[i] <= '9' && i - start < 3)
                n = n * 10 + (s[i++] - '0');
            fsNumber(n);
        } else if (a >= 'A' && a <= 'Z') {
            while (i < 127 && fsUpper(s[i]) >= 'A' && fsUpper(s[i]) <= 'Z')
                i++;
            fsWord(s + start, i - start);
        } else {
            if (a == '%' || a == '-')
                fsNumberWord(a == '%' ? 30 : 29);
            else if (a > 32)
                fsPhone('.');
            i++;
            continue;
        }
        fsPhone(' ');
    }
    return fsEnd;
}
