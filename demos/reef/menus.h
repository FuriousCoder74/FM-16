// Scale in stages to keep products inside a signed Gemini word.
int chartX(int x) { return 32 + (x / 4) * 36 / (width / 64); }
int chartY(int y) { return 24 + (y / 4) * 44 / (height / 32); }
void menu(void) {
    if (mode == CHART) {
        if (click & 1) {
            int best = 22;
            for (int i = 0; i < meta[261]; i++) {
                int d = dist(mx - chartX(meta[400 + 3*i]), my - chartY(meta[401 + 3*i]));
                if (!g[SPOTS + i] && d < best) {
                    best = d;
                    markedSchool = i + 1;
                }
            }
        }
        if (click & 2)
            markedSchool = 0;
        if (key == 77 || key == 27 || confirm()) {
            seaFill();
            go(SEA);
        }
        return;
    }
    if (mode == ERROR) {
        if (confirm() && validmedia())
            load(0);
        return;
    }
    if (mode == TITLE) {
        int h = hit(27, 26, 26, 15) ? (my / 8 - 26) / 3 : -1;
        if (h != hover && h >= 0)
            selected = h;
        hover = h;
        if (key == 337 || key == 83)
            selected = (selected + 1) % 5;
        if (key == 338 || key == 87)
            selected = (selected + 4) % 5;
        if (key >= 49 && key <= 53)
            selected = key - 49;
        if (confirm() || (click & 1 && h >= 0) || (key >= 49 && key <= 53)) {
            int i = (click & 1) ? h : selected;
            if (!i) {
                if (generation)
                    go(NEW);
                else
                    start(1);
            } else if (i == 1 && generation) {
                journal();
                if (generation)
                    load(level);
            } else if (i == 2)
                go(SCORES);
            else if (i == 3)
                go(OPTIONS);
            else if (i == 4)
                go(CREDITS);
        }
    } else if (mode == NEW || mode == RESTORE) {
        if (key == 89 || confirm() || ((click & 1) && hit(27, 27, 12, 4))) {
            if (mode == NEW)
                start(1);
            else {
                journal();
                if (generation)
                    load(level);
                else
                    go(PAUSE);
            }
        } else if (key == 27 || key == 78 || click)
            go(mode == NEW ? TITLE : PAUSE);
    } else if (mode == INTRO) {
        if (confirm() || click) {
            go(SEA);
            locate();
        }
    } else if (mode == PAUSE) {
        if (key == 27 || confirm() || ((click & 1) && hit(27, 17, 24, 3)))
            go(SEA);
        else if ((key == 76 || ((click & 1) && hit(27, 21, 24, 3))) && generation)
            go(RESTORE);
        else if (key == 81 || ((click & 1) && hit(27, 25, 24, 3)))
            load(0);
    } else if (mode == WIN) {
        if (key == 27 || key == 83)
            go(SEA);
        else if (confirm() || click) {
            if (level != 5)
                start(voyage[chapter(level) + 1]);
            else
                go(END);
        }
    } else if (mode == END) {
        if (confirm() || click) {
            load(0);
            if (mode != ERROR)
                go(CREDITS);
        }
    } else if (mode == SINK) {
        if (!--ending)
            load(0);
    } else if (mode == OPTIONS && (key == 77 || (click && hit(25, 29, 30, 3))))
        muted = !muted;
    else if (mode == OPTIONS && (key == 70 || (click && hit(25, 32, 30, 3))))
        quiet = !quiet;
    else if (key == 27 || confirm() || click)
        go(TITLE);
}
void titleview(void) {
    if (mode == TITLE) {
        panel(27, 25, 26, 18);
        for (int i = 0; i < 5; i++) {
            int y = 27 + i * 3;
            if (selected == i)
                gold(29, y, ">");
            const char *s = !i       ? "NEW GAME"
                            : i == 1 ? (generation ? "CONTINUE" : "NO SAVE")
                            : i == 2 ? "HIGH SCORES"
                            : i == 3 ? "OPTIONS + HELP"
                                     : "CREDITS";
            asm_text(33, y, s, i == selected ? 128 : 0);
        }
        text(31, 40, "ARROWS + ENTER");
    } else if (mode == OPTIONS) {
        panel(20, 11, 40, 29);
        gold(26, 13, "SAILING GUIDE");
        text(24, 16, "WASD OR ARROWS   STEER");
        text(24, 18, "SPACE   FISH OR DOCK WHEN SLOW");
        text(24, 20, "TAB   HOLD    R   ROTATE FISH");
        text(24, 22, "LEFT   HARPOON   RIGHT   BUOY");
        text(24, 24, "ESC   PAUSE OR CANCEL");
        text(24, 26, "ANCHOR POINTS TO NEAREST DOCK");
        text(24, 28, "M   SEA CHART WHILE SAILING");
        gold(26, 30, muted ? "M   MUSIC OFF" : "M   MUSIC ON");
        gold(26, 33, quiet ? "F   SOUND OFF" : "F   SOUND ON");
        text(30, 37, "ENTER TO RETURN");
    } else if (mode == SCORES) {
        panel(23, 18, 34, 24);
        gold(32, 20, "HIGH SCORES");
        for (int i = 0; i < 5; i++) {
            number(27, 24 + 3 * i, i + 1);
            text(30, 24 + 3 * i, "STAGE");
            number(36, 24 + 3 * i, chapter(scores[3 + i * 2]));
            number(44, 24 + 3 * i, scores[2 + i * 2]);
        }
        text(31, 39, "ENTER TO RETURN");
    } else if (mode == CREDITS) {
        panel(21, 22, 38, 18);
        gold(32, 25, "REEF   FM-16");
        text(25, 29, "DESIGN AND VOICE   PAUL FURIO");
        text(25, 32, "CODE ART AND SCORE   CODEX");
        text(31, 37, "ENTER TO RETURN");
    }
}
void modal(void) {
    if (mode == NEW || mode == RESTORE) {
        panel(19, 17, 42, 17);
        gold(24, 20, mode == NEW ? "REPLACE YOUR CHECKPOINT?" : "RESTORE YOUR CHECKPOINT?");
        text(24, 23, "UNSAVED PROGRESS WILL BE LOST");
        text(27, 28, "YES  ENTER     NO  ESC");
    } else if (mode == INTRO) {
        panel(17, 12, 46, 25);
        gold(23, 15, "CHAPTER");
        number(31, 15, chapter(level));
        gold(35, 15, name(level));
        text(23, 19, "HUNT");
        gold(30, 19, beast());
        text(23, 23, "SAIL TO THE JUMPING FISH");
        text(23, 25, "STOP AND PRESS SPACE TO FISH");
        text(23, 27, "YOUR FIRST CATCH DRAWS A HUNTER");
        text(23, 29, level == 7 ? "SALVAGE GOLD CHESTS FOR 60 EACH" :
                     level == 9 ? "SHOOT DURING LOCK OR RECOVERY" :
                     level == 8 ? "TURN AFTER THE WAKE LOCKS" :
                     level == 6 ? "SIDESTEP THE RUSH THEN FIRE" : "AIM WITH MOUSE AND HOLD LEFT");
        gold(29, 33, "ENTER TO SET SAIL");
    } else if (mode == PAUSE) {
        panel(24, 12, 32, 22);
        gold(35, 14, "PAUSED");
        text(28, 18, "ESC   RESUME");
        text(28, 22, "L     LOAD CHECKPOINT");
        text(28, 26, "Q     TITLE");
        text(28, 30, "SAVE IN HARBOR");
    } else if (mode == SINK) {
        gold(26, 35, "THE SEA CLAIMS ANOTHER BOAT");
        text(26, 38, "YOUR CHECKPOINT IS SAFE");
    } else if (mode == WIN || mode == END) {
        panel(16, 12, 48, 26);
        gold(22, 15, mode == END ? "THE KRAKEN FALLS. THE SEAS ARE FREE." : "VICTORY");
        if (mode == WIN)
            gold(33, 15, name(level));
        text(23, 19, "CATCHES");
        number(43, 19, G(CAUGHT));
        text(23, 21, "TOTAL EARNINGS");
        number(43, 21, G(EARNED));
        text(23, 23, "SCORE");
        number(43, 23, G(POINTS));
        if (mode == WIN) {
            gold(22, 27, "DEPARTURE DISCARDS UNSOLD FISH");
            text(22, 30, "S   RETURN TO SEA AND SELL");
            text(22, 33, "ENTER   DEPART");
        } else {
            text(22, 29, "THE LIGHTHOUSES BURN AGAIN.");
            gold(27, 33, "ENTER FOR CREDITS");
        }
    }
}
void present(void) {
    active = mode == SEA || mode == REEL;
    fm_send(frame);
    asm_wipe();
    if (mode > NEW && mode != ERROR) {
        int x = clamp(px - 320 + G(VX), 0, width - 640),
            y = clamp(py - 200 + G(VY), 0, height - 400);
        if (mode == INTRO) {
            camx = x;
            camy = y;
        }
        camx += (x - camx) / 4;
        camy += (y - camy) / 4;
    }
    ack = fm_recv();
    if (active)
        resolve();
    if (mode == CHART) {
        priority = 0x500;
        for (int i = 0; i < meta[261]; i++)
            if (!g[SPOTS + i]) {
                int x = chartX(meta[400 + 3*i]), y = chartY(meta[401 + 3*i]);
                sprite(40, x, y);
                if (markedSchool == i + 1)
                    sprite(34, x, y);
            }
        priority = 0x700;
        sprite(G(DIR), chartX(px), chartY(py));
        gold(4, 1, name(level));
        text(45, 1, "H  HARBOR    GOLD  FISHING BANK");
        text(4, 48, "LEFT  MARK SCHOOL     RIGHT  CLEAR     M  RETURN TO SEA");
    } else if (mode <= NEW)
        titleview();
    else if (mode == ERROR)
        gold(21, 24, "DISK ERROR    REMOUNT AND RESTART");
    else if (mode == HOLD || mode == PORT) {
        hud();
        holdview();
    } else {
        scene();
        if (mode == REEL)
            wheel();
    }
    modal();
    maps(mode > NEW && mode != ERROR && mode != CHART);
    W(PAL, 248);
    for (int j = 0; j < 8; j++)
        W(COLOR, mode == SEA && level == 8 && (age & 255) < 9 ? meta[37] :
                 meta[23 + j + sn(frame / 2 + j * 7) / 32]);
    display();
}
