// Single producer. List ownership crosses the pipe before HUD or device work.
void queue(int a, int b, int k, int height) {
    int u = right(a - x, b - z), d = front(a - x, b - z);
    if (d < 5 || d > 181 || absval(u) > d + d / 4 + 12 || absval(u) > 218 || n >= 99)
        return;
    int j = n++;
    while (j && sz[j - 1] < d) {
        sz[j] = sz[j - 1];
        sx[j] = sx[j - 1];
        model[j] = model[j - 1];
        sy[j] = sy[j - 1];
        j--;
    }
    sx[j] = u;
    sz[j] = d;
    model[j] = k;
    sy[j] = (height - eye) * 256;
}
int band(int d) {
    if (route == 1)
        return d / 17;
    if (level == 5)
        return clamp(d / 7, 0, 15);
    if (level == 4)
        return clamp(d / 9, 0, 15);
    return d / 12;
}
void landscape(void) {
    int angle = (U)yaw >> 6;
    asm_window(33 * 320, angle * 11 / 16, 320, 48);
    // Project scattered gravel in the local ground plane, keyed to grid.
    for (int j = -2; j <= 2; j++)
        for (int i = -2; i <= 2; i++) {
            int a = (x & -16) + 16 * i, b = (z & -16) + 16 * j;
            int hash = (a * 7 + b * 11) >> 4;
            int u = right(a + (hash & 15) - x, b + ((hash * 7) & 15) - z);
            int d = front(a + (hash & 15) - x, b + ((hash * 7) & 15) - z);
            if (d >= 8 && absval(u) < d) {
                int r = 76 + (4 + eye - elevation(b + ((hash * 7) & 15))) * 128 / d;
                if (r >= 149 || r < 40)
                    continue;
                box(160 + 128 * u / d, r, 100 / d, 1, clamp(14 - (r - 76) / 5, 0, 14) * 16 + 1);
            }
        }
}
void fm_worker(void) {
    for (;;) {
        int id = fm_recv();
        asm_begin(id);
        box(0, 0, 320, 150, -3);
        eye = elevation(z);
        landscape();
        n = 0;
        for (int i = 0; i < data[6]; i++) {
            int p = 1088 + i * 3, k = data[p + 2];
            if ((k == GATE && !locked) || (k == BARRIER && poweroff))
                k = OPEN;
            if (k == PYLON && !tile(center(data[p]), center(data[p + 1])))
                k = WRECK;
            if (k == RADAR && poweroff)
                k = WRECK;
            if (k == MINE && sweep <= 135 && step == 0)
                continue;
            queue(center(data[p]), center(data[p + 1]), k, elevation(center(data[p + 1])));
        }
        for (int i = 0; i < data[5]; i++)
            if (blast[i])
                queue(ex[i], ez[i], BLAST + (20 - blast[i]) / 4, elevation(ez[i]));
            else if (hp[i] && (!dormant(i) || level == 7))
                queue(ex[i], ez[i], TANK, elevation(ez[i]));
        for (int i = 0; i <= data[5]; i++)
            if (life[i])
                queue(bx[i], bz[i], SHOT, alt[i] / 8);
        for (int j = 0; j < n; j++)
            asm_model(sx[j], sz[j], sy[j] + band(sz[j]) * 16, model[j]);
        box(0, 0, 320, 150, -4);
        fm_send(id);
    }
}
void marker(int a, int b, int ink) {
    int scale = sweep > 135 ? 8 : 4;
    int u = right(a - x, b - z) / scale, d = front(a - x, b - z) / scale;
    if (absval(u) < 21 && absval(d) < 20)
        box(281 + u, 174 - d, 3, 3, ink);
}
void radar(void) {
    for (int j = 0; j < 3; j++)
        asm_window((153u + j * 15) * 320 + 258, 49152u + 64 * j, 49, 15);
    marker(tx, tz, 17);
    marker(200, 40, 18);
    for (int i = 0; i < data[5]; i++)
        if (hp[i] && !dormant(i))
            marker(ex[i], ez[i], friendly(i) ? 17 : 16);
    box(281, 174, 3, 3, 18);
}
void dashboard(void) {
    int dim = mode == TITLE ? 3 : 0;
    box(0, 150, 320, 50, 20);
    box(0, 150, 320, 1, 22);
    box(94, 155, 1, 40, 21);
    box(247, 155, 1, 40, 21);
    txt(7, 156, hull <= 25 ? "LOW!" : "HULL", flash ? 2 : dim);
    num(45, 156, hull, dim);
    txt(66, 156, "%", dim);
    for (int i = 0; i < 10; i++)
        box(7 + 8 * i, 167, 7, 5, hull > i * 10 ? (flash ? 18 : 16 + dim) : 21);
    txt(7, 177, "AMMO", dim);
    num(45, 177, ammo, dim);
    txt(7, 188,
        mode == TITLE   ? "OFFLINE"
        : mode == START ? "IGNITION"
        : reload        ? "RELOAD"
        : ammo          ? "READY"
                        : "EMPTY",
        3);
    txt(103, 156,
        tracking ? "WAYSTATION"
        : locked ? (char *)data + target + 3
                 : "EXIT OPEN",
        dim ? 3 : 1);
    txt(103, 167, absval(side) < 6 && along > 0 ? "AHEAD" : side < 0 ? "LEFT" : "RIGHT", dim);
    num(155, 167, range / 2, dim);
    txt(176, 167, "M", dim);
    int deg = ((U)yaw >> 7) * 45 / 64;
    num(207, 167, deg, 1);
    txt(229, 167, "H", 3);
    txt(103, 178, "RADIO", 3);
    num(140, 178, radio, 3);
    txt(163, 178, signal > 170 ? "CLEAR" : signal ? "WEAK" : "SILENT", 3);
    txt(103, 189,
        mode == REPAIR              ? "REPAIRING"
        : notice < 0                ? (route ? "FORK PROTECTED" : "SAVE FAILED")
        : home < 26 && mode == PLAY ? "E / SERVICE"
        : notice                    ? "SAVED"
        : supplied                  ? "RESUPPLIED"
        : action == 16              ? "SHOOT POWER FEED"
        : locked && range < 29      ? "E / ACTIVATE"
        : locked                    ? "GATE LOCKED"
                                    : "CROSS GATE",
        2);
    radar();
}
void panel(const char *name) {
    box(14, 16, 292, 118, 20);
    box(14, 16, 292, 2, 17);
    box(14, 130, 292, 1, 21);
    txt(26, 26, name, 1);
}
void hud(void) {
    dashboard();
    if (mode == PLAY) {
        // Direction tick remains visible beyond passive radar range.
        if (along > 0 && absval(side) <= along) {
            int t = 160 + 128 * side / along;
            box(t - 3, 146, 7, 2, 17);
            box(t, 144, 1, 3, 17);
        }
        if (x <= 17 || z <= 17 || x >= 366 || z >= 366)
            txt(8, 8, "PERIMETER", 0);
        for (int i = -1; i <= 1; i += 2) {
            box(ax + i * 6 - 2, ay, 5, 1, 16);
            box(ax, ay + i * 6 - 2, 1, 5, 16);
        }
        if (level == 7 && step == 1 && !tracking) {
            box(19, 4, 282, 13, 20);
            txt(26, 7, "WEST / CENTRAL COMMAND    EAST / SEVERANCE", 1);
        }
        if (subtitles && spoken && playing && radio == playing) {
            box(8, 122, 304, 23, 20);
            txt(15, 125, caption(playing), 2);
        }
        return;
    }
    if (mode == TITLE) {
        box(66, 7, 188, 26, 20);
        box(66, 7, 3, 26, 16);
        box(251, 7, 3, 26, 16);
        txt(76, 13, "LOW VISIBILITY", 4);
        box(85, 95, 150, 51, 20);
        txt(96, 99, "1  NEW GAME", 0);
        if (generation)
            txt(96, 108, "2  CONTINUE", 2);
        txt(96, 117, "3  OPTIONS / CONTROLS", 2);
        if (logs)
            txt(96, 126, "4  ARCHIVE", 2);
        txt(96, 135, "5  CREDITS", 2);
    } else if (mode == START) {
        box(8, 9, 304, 35, 20);
        txt(16, 14, (char *)data + 8, 1);
        txt(16, 25, "RESTORE FIELD RELAYS IN ASSIGNED ORDER.", 2);
        box(16, 37, age * 6 + 1, 2, 16);
    } else if (mode == LOG) {
        panel("FIELD ARCHIVE  /  A");
        num(140, 26, readlog, 0);
        txt(26, 47, record(readlog), 2);
        txt(26, 116, "A D / RECORDS       ENTER / RETURN", 3);
    } else if (mode == CHOICE) {
        panel(choice == 1 ? "CENTRAL COMMAND" : "SEVERANCE");
        txt(26, 50,
            choice == 1 ? "GRANT AUTHORITY. RESTORE RESCUE CHANNELS.\nBRING THE FLEET BACK UNDER "
                          "ONE COMMAND.\nACTIVATE TWO CONTROL ENDPOINTS."
                        : "REJECT AUTHORITY. LOCAL SYSTEMS SURVIVE.\nCENTRAL RESCUE AND ROUTING "
                          "WILL BE LOST.\nSHOOT TWO LINKS. ACTIVATE DISCONNECT.",
            2);
        txt(26, 107, "Y / AUTHORIZE      ESC / TURN BACK", 0);
    } else if (mode == END) {
        panel(route == 1 ? "CENTRAL COMMAND" : "SEVERANCE");
        txt(26, 43,
            route == 1 ? "CENTRAL AUTHORITY ESTABLISHED.\nLOCAL MISSIONS RESUMED.\nEVACUATION "
                         "CHANNEL RESTORED.\nAUTHORIZATION: YOUR SIGNATURE.\n\nFOR THE FIRST TIME "
                         "IN DECADES, THE NETWORK\nKNOWS WHOSE ORDERS TO FOLLOW."
                       : "MASTER LINK DISCONNECTED.\nCENTRAL AUTHORIZATION UNAVAILABLE.\nLOCAL "
                         "SYSTEMS REMAIN ACTIVE.\n\nNO FURTHER ORDERS WERE RECEIVED.",
            2);
        txt(26, 119, "ENTER / TITLE     CONTINUE / REPLAY FORK", 0);
    } else if (mode == BAY || mode == REPAIR) {
        panel("WAYSTATION  /  SAFE");
        txt(26, 48, mode == REPAIR ? "REPAIRING" : hull == 100 ? "FULL HULL" : "HULL DAMAGE", 0);
        txt(26, 70, "1  REPAIR\n2  SAVE CHECKPOINT\n3  RESUPPLY\n4  DEPART", 2);
    } else if (mode == MAP) {
        panel((char *)data + 8);
        for (int i = 0; i < data[6]; i++) {
            int p = 1088 + i * 3;
            int k = data[p + 2];
            if (k == MINE && !step && sweep <= 135)
                continue;
            box(35 + data[p] * 4, 124 - data[p + 1] * 4, 3, 3,
                k == MINE                    ? 16
                : k == STATION || k == CACHE ? 18
                                             : 19);
        }
        box(33 + tx / 4, 126 - tz / 4, 4, 4, 17);
        txt(144, 47, "NORTH UP / SOUTH BAY\nCROSS / YOU\nSQUARE / OBJECTIVE", 2);
        box(31 + x / 4, 127 - z / 4, 8, 1, 16);
        box(34 + x / 4, 124 - z / 4, 1, 8, 16);
        txt(144, 81,
            level == 7 && step == 1   ? "WEST CMD / EAST CUT"
            : level == 6 && !poweroff ? "CUT FEED OR GO WEST"
            : level == 5              ? "SWEEP FOR MINES"
            : action == 16            ? "SHOOT MARKED FEED"
                                      : "T / TRACK BAY IN PLAY",
            1);
        txt(144, 103, locked ? "GATE LOCKED" : "GATE OPEN", 0);
    } else if (mode == HELP) {
        panel("CONTROLS");
        txt(26, 42,
            "W S / DRIVE    A D / TURN    SPACE / STOP\nMOUSE OR J K I U / TURRET\nCLICK OR F OR "
            "CTRL / FIRE\nE OR RIGHT CLICK / USE\nR / SWEEP    M / MAP    L / RECORDS\nT / TRACK "
            "BAY    ESC / PAUSE OR BACK",
            2);
        txt(26, 104, "1 MASTER    2 RADIO    3 FX", 1);
        num(80, 104, volume, 0);
        num(148, 104, radioVolume, 0);
        num(201, 104, fxVolume, 0);
        txt(26, 116, mute ? "M / MUTED" : "M / SOUND ON", 0);
        txt(124, 116, subtitles ? "4 / CAPTIONS ON" : "4 / CAPTIONS OFF", 2);
    } else if (mode == PAUSE) {
        panel("PAUSED");
        txt(26, 54, "1  OPTIONS\n2  RELOAD / LOSE UNSAVED PROGRESS\nENTER / RESUME", 2);
    } else if (mode == DEAD) {
        panel("HULL BREACH");
        txt(26, 62, "ENTER / RETRY FROM WAYSTATION", 2);
    } else {
        panel("LOW VISIBILITY");
        txt(26, 55, "PAUL FURIO  /  VOICES AND DESIGN\nFM-16  /  PRISM3D + CLOVER\n\nENTER / TITLE",
            2);
    }
}
