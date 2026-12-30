/* The two framebuffer strips are left clear by both maps. The central
 * menu surface is split between four 64x64 high priority sprites. */
#define rect(x, y, w, h, c) asm_rect((y) * 320u + (x), w, h, c)
#define hud(x, y, s, c) asm_text((y) * 320u + (x), s, c, 0)
#define label(x, y, s, c) asm_text((y) * 256u + (x) * 8, s, c, 1)
#define SPR(u, v, s, f) asm_sprite((u) - cam, v, s, (f) | 0x501)
int theme = -1, lowFX;
void marker(int u, int v, int id) {
    SPR(u - 8, v - 8, S_MARK + id * 4, 0x828);
}
void machinery(void) {
    int d = phase ? -1 : 1;
    SPR(a[5] - 16, 61, S_FAN, 0xd0);
    SPR(a[2] - 16, lift, S_LIFT, 0x30);
    if (variant)
        SPR(variant * 128 - 16, 80, S_LIFT, 0x30);
    if (room || level) {
        int u = a[3], v = a[4];
        if (arc >= 96)
            SPR(u - 8, v - 64, S_ARC + ((frames >> 1) & 3) * 16, 0x68);
        else {
            SPR(u - 8, v - 6, S_FIRE, 8);
            if (arc >= 60 && (frames & 4))
                marker(u, v - 32, 1);
        }
    }
    for (int i = 0; i < 5; i++) {
        const U *p = floorData + i * 4;
        if (p[3])
            for (int j = 0; j < 3; j++) {
                int u = p[0] + 12 + 24 * j + d * ((frames >> 1) & 15) + (phase ? 16 : 0);
                SPR(u - 4, p[2], S_SPARK, 0);
            }
    }
    if (beam) {
        if (beam <= 8) {
            for (int j = 0; j < 3; j++)
                SPR(lockX - 8, 12 + j * 56, S_ARC + (frames & 3) * 16, 0x868);
        } else {
            marker(lockX, 39, 1);
            for (int j = 0; j < 6; j++)
                SPR(lockX - 4, 47 + j * 20 + (frames & 15), S_AIM, 0x200);
        }
    }
    if (vent && pulse >= 86) {
        for (int j = -1; j <= 1; j++) {
            if (pulse >= 128)
                SPR(vent + j * 32 - 16, 160, S_VENT + ((frames >> 2) & 1) * 8, 0x830);
            else if (frames & 4)
                marker(vent + j * 32, 166, 1);
        }
    }
    int target = active || action == EXIT || action == LINK;
    if (a[6]) {
        SPR(a[6] - 16, a[7] - 32, action == LINK ? S_LINK : S_TERM + (target ? action - 1 : 3) * 16,
            0x50);
        if (target)
            marker(a[6], a[7] - 42 + ((frames >> 3) & 1), nearby ? 2 : 1);
    }
    if (!(loot & (1 << room)))
        marker(cacheX, cacheY - ((frames >> 3) & 1), 3);
    if (shutter)
        SPR(barrier - 8, 124, S_SHUTTER, 0x68);
    else if (arc >= 34 && arc < 64 && (frames & 4))
        marker(barrier, 164, 1);
    if (gate || seal) {
        int open = seal ? seal / 4 : 0;
        SPR(560, 12, S_GATE, 0x68);
        SPR(560, 76 - open, S_GATE, 0x68);
        if (!seal || seal < 26)
            SPR(560, 124 - open, S_GATE, 0x68);
    } else if (room < lastRoom)
        marker(620, 118, 0);
}
void sparks(void) {
    if (phase == 2 && !lowFX && asm_free() >= 7) {
        for (int i = 0; i < 7; i++) {
            int t = (frames + i * 7) & 31;
            SPR(cam + 66 + i * 31 + t / 2, 49 + (t * t >> 4), S_SPARK, 0);
        }
    }
}
void actors(void) {
    for (int i = 0; i < 4; i++)
        if (armor[i] && !(blink[i] & 2)) {
            int u = ex[i], v = ey[i], t = kind[i],
                warning = alarm[i] <= 25 && (t != 3 || phase != 1);
            int frame = t == 3 ? y < v - 9 : (frames >> 3) & 1;
            SPR(u - 16, v - (t == 2 ? 16 : 17),
                (t == 4 ? S_WARDEN : S_BOT + (t - 1) * 32) + 16 * frame, 0x250 + (x < u ? 2 : 0));
            if (warning && mode == PLAY) {
                for (int j = 1; j <= 3; j++)
                    SPR(u + (x - u) * j / 4 - 4, v + (y - 13 - v) * j / 4 - 4, S_AIM, 0x200);
                if (frames & 4)
                    marker(u, v - 23, 1);
            }
        }
    for (int i = 0; i < 14; i++)
        if (life[i])
            SPR((bx[i] >> 4) - 8, (by[i] >> 4) - 4, i < 6 ? S_PULSE : S_FIRE,
                0x808 + (dx[i] < 0 ? 2 : 0));
    int frame = climb            ? ((frames >> 3) & 1) + 2
                : !ground        ? 6
                : absval(vx) > 4 ? 1 + (frames >> 2) % 5
                                 : 0;
    if (dash && asm_free() >= 6)
        for (int j = 0; j < 4; j++)
            SPR(x - facing * (10 + j * 5), y - 11 - j * 3, S_ION, 0);
    if (!(hurt & 4))
        SPR(x - 16, y - 28, S_RUN + frame * 16, 0xa50 + (facing < 0 ? 2 : 0));
    if (boom) {
        SPR(blastX - 16, blastY - 16, S_BLAST + (18 - boom) / 3 * 16, 0x850);
        if (!lowFX && asm_free() >= 6)
            for (int j = 0; j < 6; j++) {
                int age = 18 - boom;
                SPR(blastX + (j - 3) * age,
                    clamp(blastY - age * (j % 3 + 1) + age * age / 6, 15, 180), S_SPARK, 0x800);
            }
    }
}
void instruments(void) {
    hud(5, 2, "SHIELD", 0);
    for (int i = 0; i < 5; i++)
        rect(45 + 9 * i, 2, 7, 7, i < hp ? (hurt ? 14 : 44) : 4);
    hud(98, 2, "NODE", 0);
    hud(128, 2, number(nodes), 1);
    hud(134, 2, "/", 0);
    hud(140, 2, number(need), 0);
    hud(155, 2, phase == 2 ? "DATA OK" : "DATA --", phase == 2 ? 1 : 0);
    if (phase == 2) {
        hud(222, 2, "ESCAPE 00:", 2);
        if (seconds < 10)
            hud(282, 2, "0", 2);
        hud(seconds < 10 ? 288 : 282, 2, number(seconds), seconds <= 10 ? 3 : 2);
    } else {
        hud(225, 2, zone(tile), 2);
        hud(304, 2, number(room + 1), 1);
    }
    rect(0, 10, 320, 1, flash ? 13 : 5);
    if (!cool)
        rect(45, 10, 43, 1, 44);
    rect(0, 188, 320, 1, 5);
    if (beam > 8 && absval(lockX - x) < 21) {
        hud(6, 191, "TARGET LOCK   MOVE AWAY FROM THE BEAM", 3);
    } else if (nearby && (active || action == EXIT || action == LINK)) {
        hud(6, 191,
            action == NODE   ? "E / C   CUT POWER"
            : action == DATA ? (level == 4 ? "E / C   ERASE DIRECTOR" : "E / C   TAKE ARCHIVE")
            : action == LINK ? "E / C   VENT LINK   SKIP ONE ROOM"
                             : "E / C   SEAL AIRLOCK",
            2);
    } else if (x > 602 && y > 148 && room < lastRoom) {
        hud(6, 191, "JUMP TO THE AIRLOCK >>>", 2);
    } else if (action == BOSS && gate) {
        hud(6, 191, "DESTROY WARDEN", 2);
        rect(100, 193, 120, 4, 5);
        rect(100, 193, armor[2] * 120 / (level == 4 ? 30 : 18), 4, 13);
        hud(228, 191, "DASH VOLLEYS", 0);
    } else if (action == LINK && x < a[6] + 50) {
        hud(6, 191, "CLIMB TO LNK FOR SHORTCUT OR RUN RIGHT >>>", 1);
    } else if (!room && level && x < 185) {
        hud(6, 191, sector(level), 2);
        hud(84, 191,
            level == 4   ? "CUT POWER AND ERASE DIRECTOR"
            : level == 3 ? "MOVE WHEN THE RELAY LOCKS ON"
            : level == 2 ? "BREAK THROUGH THE WARDEN"
                         : "CUT ALL NODES   WATCH THE FLOOR",
            0);
    } else if (!room && x < 135 && ((elapsed / 3) & 1)) {
        hud(6, 191, "FIND GRID CONTROL >>>   CYAN + RESTORES SHIELD", 1);
    } else if (room == 0) {
        hud(6, 191, "A/D MOVE  SPACE JUMP  LMB FIRE  RMB DASH  E USE", 0);
    } else if (gate) {
        hud(6, 191,
            action == DATA ? (level == 4 ? "CLIMB TO GET AND ERASE DIRECTOR"
                                         : "CLIMB THE LADDER AND TAKE THE ARCHIVE")
            : tile == 2    ? "CLIMB RIGHT THEN JUMP LEFT TO PWR"
                           : "CLIMB THE LADDER TO CUT POWER",
            2);
        hud(283, 191, x > a[6] ? "<<<" : ">>>", 1);
    } else {
        hud(6, 191,
            phase == 2 ? "ESCAPE   REACH THE AIRLOCK >>>"
            : phase    ? (level == 4 ? "ERASE DIRECTOR >>>" : "RECOVER THE ARCHIVE >>>")
            : level    ? "DISABLE POWER NODES >>>"
                       : "FIND GRID CONTROL >>>",
            1);
        hud(263, 191, "KILLS", 0);
        hud(303, 191, number(kills), 2);
    }
}
// Reuse the inactive menu page for one 32-column radio strip below the HUD.
// In pause and result screens the status bar itself is free for the caption.
void subtitles(void) {
    if (mode != PLAY) {
        hud(5, 2, "DIRECTOR:", 1);
        hud(65, 2, line, 0);
        return;
    }
    for (int i = 0; i < 4; i++) {
        int cell = page * 256 + i * 64;
        asm_rect(cell * 64u, 64, 16, -3);
        // Priority 14 keeps the runner visible at the top of a high jump.
        asm_sprite(32 + i * 64, 11, cell, 0x4e39);
    }
    label(1, 4, "DIRECTOR:", 1);
    label(11, 4, line, 0);
}
void bar(int row, const char *s) {
    int y = mode == OPTIONS ? 6 + row * 11 : 10 + row * 12;
    label(9, y, s, menu == row ? 1 : 0);
    if (menu == row)
        label(6, y, ">", 2);
}
void panel(void) {
    asm_rect(page * 16384u, 64, 256, -3);
    int top = mode == TITLE ? 103 : mode == WON && level == 4 ? 112 : 68;
    for (int i = 0; i < 4; i++) {
        asm_sprite(32 + i * 64, top, page * 256 + i * 64, 0x4f79);
        asm_sprite(32 + i * 64, top, S_EDGE, 0xf19);
        asm_sprite(32 + i * 64, top + 56, S_EDGE, 0xf1f);
        if (mode == TITLE)
            asm_sprite(32 + i * 64, 22, S_LOGO + i * 64, 0xf79);
    }
    if (mode == TITLE) {
        bar(0, level ? "START SECTOR" : "START CAMPAIGN");
        bar(1, "NEW SEED");
        bar(2, "OPTIONS");
        bar(3, "CREDITS");
        label(20, 22, number(seed), 2);
        hud(6, 2, "FM-16", 1);
        hud(79, 2, "<   SECTOR", 0);
        hud(146, 2, number(level + 1), 1);
        hud(158, 2, sector(level), 2);
        hud(228, 2, ">", 0);
        hud(265, 2, "SEED", 0);
        hud(296, 2, number(seed), 2);
        hud(8, 191, "W/S SELECT   A/D SECTOR   ENTER START   ESC EXIT", 0);
    } else if (mode == OPTIONS) {
        bar(0, voiceOff ? "VOICE OFF" : "VOICE ON");
        bar(1, fxOff ? "SFX OFF" : "SFX ON");
        bar(2, lowFX ? "VISUALS LOW" : "VISUALS FULL");
        bar(3, musicOff ? "MUSIC OFF" : "MUSIC ON");
        bar(4, "BACK");
        hud(63, 191, "ENTER TOGGLE    ESC OR DASH BACK", 2);
    } else if (mode == CREDITS) {
        label(6, 6, "PROJECT BLACKOUT", 1);
        label(4, 20, "GEMINI-16 / PRISM / CLOVER", 0);
        label(4, 32, "DIRECTOR BY FURYSPEAK", 0);
        label(4, 43, "MUSIC IN CLOVERTRACKER", 0);
        label(4, 53, "FM-16    2026   /   BACK", 2);
    } else if (mode == PAUSED) {
        // Leave the top strip free for DIRECTOR during a paused line.
        hud(5, 191, sector(level), 2);
        hud(70, 191, zone(tile), 0);
        for (int i = 0; i <= lastRoom; i++) {
            int t = routes[level * 12 + i];
            if (level && layout[i] == 2)
                t = alternate[t];
            int a = actions[t], u = 141 + i * 11;
            hud(u, 191, a == NODE ? "N" : a == DATA ? "D" : a == LINK ? "L"
                      : a == BOSS ? "W" : a == EXIT ? "E" : "-",
                a == NODE && (visitedNodes & (1 << i)) ? 3 : i == room ? 1 : 0);
            if (i == room)
                rect(u - 2, 189, 10, 2, 44);
        }
        label(3, 5, "PAUSED   /   ESC RESUME", 1);
        label(3, 17, "A D MOVE   W S CLIMB", 0);
        label(3, 28, "SPACE JUMP   LEFT CLICK FIRE", 0);
        label(3, 39, "RIGHT CLICK DASH   E USE", 0);
        label(3, 51, "R RETRY    Q TITLE", 2);
        hud(275, 191, number(room + 1), 1);
        hud(289, 191, "/", 0);
        hud(297, 191, number(lastRoom + 1), 1);
    } else if (mode == WON && level == 4) {
        label(4, 6, startLevel ? "REACTOR DESTROYED" : "HOSTILE SYSTEM OFFLINE", 1);
        label(4, 18, "SECTORS", 0);
        label(14, 18, number(5 - startLevel), 2);
        label(18, 18, "HITS", 0);
        label(24, 18, number(totalHits + damage), 2);
        label(4, 29, "KILLS", 0);
        label(14, 29, number(totalKills + kills), 2);
        label(18, 29, "TIME", 0);
        label(24, 29, number(totalTime + elapsed), 2);
        label(4, 40, "TOTAL", 0);
        label(14, 40, number(banked + points()), 1);
        label(4, 51, "ENTER   RETURN TO TITLE", 2);
        hud(50, 191, "SIGNAL LOST   /   TRANSMISSION ENDS", 1);
    } else {
        if (mode == WON) {
            label(2, 5, "EXTRACTED     RANK", 1);
            label(23, 5, damage == 0 && elapsed < 90 ? "S" : damage < 4 ? "A" : "B", 2);
        } else
            label(2, 5, hp ? "LOCKDOWN   TIME EXPIRED" : "SHIELD DEPLETED", 3);
        label(2, 17, "TIME", 0);
        label(8, 17, number(elapsed), 2);
        label(14, 17, "HITS", 0);
        label(20, 17, number(damage), 2);
        label(2, 28, "KILLS", 0);
        label(8, 28, number(kills), 2);
        label(14, 28, "NODES", 0);
        label(20, 28, number(nodes), 2);
        label(21, 28, "/", 0);
        label(22, 28, number(need), 0);
        label(2, 39, "SCORE", 0);
        label(8, 39, number(points()), 1);
        label(14, 39, "BONUS", 0);
        label(20, 39, number(bonus), 1);
        if (mode == WON) {
            label(2, 51, "NEXT", 0);
            label(8, 51, sector(level + 1), 1);
            label(21, 51, "ENTER >>>", 2);
            hud(6, 191, "A/D KIT   <", 0);
            hud(81, 191,
                choice == 0   ? "RAPID FIRE"
                : choice == 1 ? "FAST DASH"
                              : "DOUBLE REPAIR",
                1);
            hud(164, 191, ">    TOTAL", 0);
            hud(235, 191, number(banked + points()), 2);
        } else
            label(2, 51, "ENTER RETRY   ESC TITLE", 2);
    }
}
int control(void) {
    int ok = press & (JUMP | ENTER | USE);
    if (mode == PLAY) {
        if (press & ESC) {
            mode = PAUSED;
            W(MASTER, 0);
        }
    } else if (mode == PAUSED) {
        if ((press & ESC) || ok || down('R') || down('Q')) {
            mode = PLAY;
            W(MASTER, 198);
            if (down('R'))
                restart();
            else if (down('Q')) {
                cancel();
                mode = TITLE;
                menu = 0;
            }
        }
    } else if (mode == WON || mode == LOST) {
        if (press & LEFT)
            choice = (choice + 2) % 3;
        if (press & RIGHT)
            choice = (choice + 1) % 3;
        if ((press & ESC) || (mode == WON && level == 4 && ok)) {
            cancel();
            mode = TITLE;
            menu = 0;
            if (level == 4 && ok)
                level = 0;
        } else if (ok) {
            if (mode == WON) {
                banked += points();
                totalHits += damage;
                totalKills += kills;
                totalTime += elapsed;
                kit = choice + 1;
                level++;
            }
            restart();
        }
    } else if (mode == CREDITS) {
        if (ok || (press & ESC))
            mode = TITLE;
    } else {
        if (mode == TITLE && (press & (LEFT | RIGHT)))
            level = (level + ((press & LEFT) ? 4 : 1)) % 5;
        int rows = mode == TITLE ? 4 : 5;
        if (press & UP)
            menu = (menu + rows - 1) % rows;
        if (press & DOWN)
            menu = (menu + 1) % rows;
        if ((press & ESC) || (mode == OPTIONS && (press & DASH))) {
            if (mode == TITLE)
                return 1;
            mode = TITLE;
            menu = 0;
        } else if (ok && mode == TITLE) {
            if (!menu) {
                music(0);
                startLevel = level;
                totalTime = totalHits = totalKills = banked = 0;
                kit = level ? 1 : 0;
                restart();
            } else if (menu == 1) {
                seed = (seed + 1) % 1000;
                menu = 0;
            } else {
                mode = menu == 2 ? OPTIONS : CREDITS;
                menu = 0;
            }
        } else if (ok) {
            if (menu == 0)
                voiceOff = !voiceOff;
            if (menu == 1)
                fxOff = !fxOff;
            if (menu == 2)
                lowFX = !lowFX;
            if (menu == 3)
                musicOff = !musicOff;
            if (menu == 4) {
                mode = TITLE;
                menu = 0;
            }
        }
    }
    return 0;
}
int draw(void) {
    int title = mode == TITLE || mode == OPTIONS || mode == CREDITS;
    int finale = mode == WON && level == 4;
    int themeNow = title           ? (level ? level + 4 : 0)
                   : blackout > 18 ? 4
                   : phase == 2    ? 3
                   : level         ? level + 4
                   : phase         ? 3
                   : room == 1     ? 1
                   : room == 2     ? 2
                                   : 0;
    int raster = (frames >> 3) % 6;
    if (!title && !finale && phase == 2 && !lowFX)
        raster += 6;
    page = !page;
    asm_start(page);
    if (title)
        cam = absval(((frames >> 1) & 511) - 256);
    int saved = cam;
    if (!title && shake && !lowFX)
        cam = clamp(cam + ((frames & 2) ? 2 : -2), 0, 320);
    int scenery = title ? 0 : room;
    if (level)
        scenery = level + 5 + (!title && (room & 1) && action != BOSS ? 4 : 0);
    if (finale)
        asm_maps(15, (frames >> 1) % 320, 0, 14);
    else
        asm_maps(title ? 0 : tile, cam, (frames >> 1) & 31, scenery);
    rect(0, 0, 320, 12, 1);
    rect(0, 188, 320, 12, 1);
    rect(0, 12, 320, 64, -4 - level);
    if (!lowFX)
        rect(absval((frames & 255) - 128) + 52, 12, 96, 64, -2);
    if (finale) {
        int t = (frames + 80) & 511;
        asm_sprite(t - 64, 45 + absval((t & 63) - 32) / 5, S_SHIP + ((frames >> 2) & 1) * 32,
                   0xf59);
        if (caption)
            subtitles();
    } else if (!title) {
        // Reserve the caption sprites before cosmetic debris can use them.
        if (caption)
            subtitles();
        machinery();
        if (mode == PLAY) {
            actors();
            sparks();
        } else if (mode == PAUSED)
            actors();
        if (mode == PLAY)
            instruments();
    }
    if (title) {
        SPR(344, 61, S_FAN, 0xd0);
        if (mode == TITLE) {
            // Five segment campaign selector under the logo.
            for (int j = 0; j < 5; j++)
                asm_sprite(111 + j * 22, 87, j == level ? S_PULSE : S_FIRE, 0xf09);
        }
    }
    if (mode != PLAY)
        panel();
    if (asm_submit())
        return 1;
    if (asm_present(26624u + raster * 3200u))
        return 1;
    if (themeNow != theme) {
        asm_palette(inks + themeNow * 64);
        theme = themeNow;
    }
    cam = saved;
    return 0;
}
