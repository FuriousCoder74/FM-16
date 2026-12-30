// Core 1 writes only the scene range. Core 0 builds its HUD concurrently.
#define scene_box(x, y, w, h, c) asm_scene_rect((y) * 320u + (x), w, h, c)
// Seven units leave four units of forward depth even at the viewport
// edge. Clamp only the camera, never the simulation or the saved position.
int viewX, viewZ;
void camera(void) {
    viewX = x;
    viewZ = z;
    int dx = (x & 15) - 8, dz = (z & 15) - 8;
    int sx = dx < 0 ? -1 : 1, sz = dz < 0 ? -1 : 1;
    int edgeX = x - dx + 16 * sx, edgeZ = z - dz + 16 * sz;
    int gapX = 8 - absval(dx), gapZ = 8 - absval(dz);
    // Ease around an outside corner as it comes alongside the hull.
    int corner = gapX < 7 && gapZ < 7 && tile(edgeX, edgeZ);
    if (gapX < 7) {
        if (tile(edgeX, z))
            viewX -= sx * (7 - gapX);
        else if (corner)
            viewX -= sx * ((7 - gapX) * (7 - gapZ) / 7);
    }
    if (gapZ < 7) {
        if (tile(x, edgeZ))
            viewZ -= sz * (7 - gapZ);
        else if (corner)
            viewZ -= sz * ((7 - gapX) * (7 - gapZ) / 7);
    }
}
int order[100], worldX[100], worldZ[100];
int solid(int k) {
    return k < BLAST && k != SHOT;
}
void queue(int a, int b, int k, int height) {
    int u = right(a - viewX, b - viewZ), d = front(a - viewX, b - viewZ);
    if (d < (solid(k) ? -8 : 5) || d > 181 || absval(u) > d + d / 4 + 20 || absval(u) > 218 || n >= 99)
        return;
    int j = n++, slot = j;
    while (slot && sz[order[slot - 1]] < d) {
        order[slot] = order[slot - 1];
        slot--;
    }
    order[slot] = j;
    worldX[j] = a - viewX;
    worldZ[j] = b - viewZ;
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
    asm_scene_window(33 * 320, angle * 11 / 16, 320, 48);
    // Hash world cells, so a patch of gravel stays put through a turn.
    for (int j = -3; j <= 3; j++)
        for (int i = -3; i <= 3; i++) {
            int a = (viewX & -8) + 8 * i, b = (viewZ & -8) + 8 * j;
            int hash = (a * 7 + b * 11) >> 3;
            a += hash & 7;
            b += (hash * 5 + (a >> 3)) & 7;
            int d = front(a - viewX, b - viewZ);
            if (d < 8 || d > 28)
                continue;
            int u = right(a - viewX, b - viewZ);
            if (absval(u) >= d)
                continue;
            int r = 76 + (4 + eye - elevation(b)) * 128 / d;
            if (r >= 147 || r < 78)
                continue;
            int left = 160 + 128 * u / d, w = (64 + (hash & 63)) / d;
            int fog = clamp(14 - (r - 76) / 5, 0, 14) * 16;
            scene_box(left, r, w, 1, fog);
            if (d < 19) {
                scene_box(left + 2, r - 1, w / 2, 1, fog + 6);
                scene_box(left - 4, r + 2, 2, 1, fog + 4);
            }
        }
}
int exposed(int a, int b) {
    int t = tile(viewX + a, viewZ + b);
    return t != WALL + 1 && t != BARRIER + 1;
}
void wall(int a, int b, int fog, int base) {
    if (b > 8 && exposed(a, b - 16))
        asm_solid(a, b, fog, base);
    if (a < -8 && exposed(a + 16, b))
        asm_solid(a, b, fog, base + 1);
    if (b < -8 && exposed(a, b + 16))
        asm_solid(a, b, fog, base + 2);
    if (a > 8 && exposed(a - 16, b))
        asm_solid(a, b, fog, base + 3);
}
void fm_worker(void) {
    for (;;) {
        int id = fm_recv();
        if (id > 2) {
            asm_retarget(id - 2);
            fm_send(id - 2);
            continue;
        }
        asm_begin(id);
        eye = elevation(viewZ);
        landscape();
        n = 0;
        for (int i = 0; i < data[6]; i++) {
            int k = data[1090 + i * 3];
            if ((k == GATE && !locked) || (k == BARRIER && poweroff))
                k = OPEN;
            if (k == PYLON && !tile(siteX[i], siteZ[i]))
                k = WRECK;
            if (k == RADAR && poweroff)
                k = WRECK;
            if (k == MINE && sweep <= 135 && step == 0)
                continue;
            queue(siteX[i], siteZ[i], k, siteHeight[i]);
        }
        for (int i = 0; i < data[5]; i++)
            if (blast[i])
                queue(ex[i], ez[i], BLAST + (20 - blast[i]) / 4, elevation(ez[i]));
            else if (hp[i] && (!dormant(i) || level == 7))
                queue(ex[i], ez[i], TANK, elevation(ez[i]));
        for (int i = 0; i <= data[5]; i++)
            if (life[i])
                queue(bx[i], bz[i], SHOT, alt[i] / 8);
        asm_view(sn, cs);
        for (int slot = 0; slot < n; slot++) {
            int j = order[slot];
            int k = model[j], fog = sy[j] + band(sz[j] < 0 ? 0 : sz[j]) * 16;
            if (!solid(k)) {
                asm_model(sx[j], sz[j], fog, k);
                continue;
            }
            int a = worldX[j], b = worldZ[j];
            if (k == WALL || k == BARRIER) {
                wall(a, b, fog, k == WALL ? 25 : 29);
                continue;
            }
            asm_solid(a, b, fog, k);
            if (k == TANK) {
                // Turret local +Z points back at the player. Project its
                // bearing into camera space independently of the chassis.
                int d = dist(a, b);
                int i = 0;
                while (i < data[5] && (ex[i] != viewX + a || ez[i] != viewZ + b))
                    i++;
                if (i < data[5] && cool[i] > 18 && cool[i] < 76) {
                    // Between salvos the gun follows the hull's travel.
                    int dir = (clock30 & 128) ? 1 : -1;
                    asm_view(-cs * dir, sn * dir);
                    asm_solid(-b * dir, a * dir, fog, 24);
                    asm_view(sn, cs);
                } else if (d > 0) {
                    asm_view(sx[j] * 64 / d, -sz[j] * 64 / d);
                    asm_solid(0, -d, fog, 24);
                    asm_view(sn, cs);
                }
            }
        }
        scene_box(0, 0, 320, 150, -4);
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
    if (sweep > 135) {
        int angle = (180 - sweep) * 1456u;
        int u = asm_sin(angle), d = asm_sin(angle + 16384u);
        for (int r = 3; r <= 19; r += 2)
            box(282 + u * r / 64, 175 - d * r / 64, 1, 1, 17);
    }
    if (sweep)
        box(259, 197, sweep / 4 + 1, 1, sweep > 135 ? 17 : 19);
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
// Bank 3 contains a rain tile and a snow tile. Scroll across the wrap
// in both axes without ever reading across the other tile or the HUD.
void weather(void) {
    int snow = level == 5;
    U time = clock30;
    int start = ((U)yaw / 64 + time * (snow ? 2 : 3)) & 255;
    int v = (0u - time * (snow ? 1 : 7)) & 127;
    // Find the first (possibly clipped) copy on each axis, then repeat
    // at the tile pitch. Never touch a transparent cell or cross a bank.
    int end = snow ? SNOW_END : RAIN_END;
    for (int i = snow ? RAIN_END : 0; i < end; i += 4) {
        int a = patches[i], b = patches[i + 1];
        int w = patches[i + 2], h = patches[i + 3];
        int left = ((a - start + w - 1) & 255) - w + 1;
        int top = ((b - v + h - 1) & 127) - h + 1;
        for (int j = top; j < 150; j += 128) {
            int y0 = j < 0 ? 0 : j;
            int y1 = j + h > 150 ? 150 : j + h;
            U src = snow * 32768u + (b + y0 - j) * 256u + a;
            for (int k = left; k < 320; k += 256) {
                int x0 = k < 0 ? 0 : k;
                int x1 = k + w > 320 ? 320 : k + w;
                asm_weather(y0 * 320u + x0, src + (x0 - k), x1 - x0, y1 - y0);
            }
        }
    }
    // Faster flakes and drops close to the windshield.
    for (int i = 0; i < 18; i++) {
        int a = (i * 137u - time * 4u - (U)yaw / 32) & 511;
        int b = (time * (snow ? 3 : 11) + i * 47u) & 255;
        if (a < 318 && b < 143)
            box(a, b, snow ? 2 : 1, snow ? 2 : 6, 15);
    }
}

// Bracket the nearest visible patrol during an active sweep. Radar
// returns behind cover stay on the scope, not on the gun sight.
int scanned;
void contacts(void) {
    int best = 182, cx = 0, cy = 0, width = 0, ink = 0;
    for (int i = 0; i < data[5]; i++) {
        if (!hp[i] || dormant(i))
            continue;
        int a = ex[i] - viewX, b = ez[i] - viewZ;
        int d = front(a, b), u = right(a, b), r = dist(a, b);
        if (d < 8 || r >= best || absval(u) >= d || blocked(x, z, ex[i], ez[i]))
            continue;
        best = r;
        scanned = i + 1;
        cx = 160 + 128 * u / d;
        cy = clamp(76 + 128 * (elevation(viewZ) - elevation(ez[i])) / d, 40, 98);
        width = clamp(1200 / d, 12, 48);
        ink = friendly(i) ? 17 : 16;
    }
    if (!scanned)
        return;
    int h = width / 2 + 3;
    for (int side = -1; side <= 1; side += 2) {
        int edge = clamp(cx + width * side, 3, 315);
        box(edge, cy - h, 1, 6, ink);
        box(edge, cy + h - 5, 1, 6, ink);
        box(edge - (side > 0 ? 4 : 0), cy - h, 5, 1, ink);
        box(edge - (side > 0 ? 4 : 0), cy + h, 5, 1, ink);
    }
    int row = cy - h - 11;
    box(cx - 17, row - 1, 34, 9, 20);
    num(cx - 14, row,best / 2, ink - 16);
    txt(cx + 7, row, "M", ink - 16);
}
void hud(void) {
    scanned = 0;
    dashboard();
    if (mode == PLAY) {
        if (level == 3 || level == 5)
            weather();
        if (sweep > 135)
            contacts();
        // The reload strip follows the sight. Hits light the incoming edge.
        if (reload)
            box(ax - 10, ay + 10, 1 + (24 - reload) * 19 / 24, 1, 17);
        if (flash && (impactX || impactZ)) {
            int a = right(impactX, impactZ), b = front(impactX, impactZ);
            if (absval(a) > absval(b))
                box(a < 0 ? 3 : 314, 60, 3, 31, 18);
            else
                box(145, b > 0 ? 2 : 140, 30, 3, 18);
        }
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
        printRecord();
        txt(26, 47, printing ? printLine : record(readlog), 2);
        txt(26, 116, printing ? "SPACE / SHOW ALL    ENTER / RETURN"
                               : "A D / RECORDS       ENTER / RETURN", 3);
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
        for (int j = 0; j < trailCount; j++) {
            int i = (trailHead + 32 - trailCount + j) & 31;
            box(34 + trailX[i], 127 - trailZ[i], 2, 2, j + 8 < trailCount ? 22 : 18);
        }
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
        if (sweep > 135)
            for (int i = 0; i < data[5]; i++)
                if (hp[i] && !dormant(i))
                    box(33 + ex[i]/4, 126 - ez[i]/4, 3, 3, friendly(i) ? 17 : 16);
        txt(144, 92, sweep > 135 ? "LIVE SWEEP" : "DOTS / RECENT PATH", 2);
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
