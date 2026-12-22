// A cargo record is (species+1, row*8+column, rotation, persistent ID).
int masks[16] = {1, 3, 17, 19, 51, 626, 35, 7, 55, 15, 103, 39, 239, 99, 62, 49};
int price[16] = {6, 9, 12, 19, 23, 27, 21, 25, 41, 46, 53, 43, 70, 65, 90, 80};
int grid[48], choice, preview, grab, valid, shape, wid, high, total, offer, release;
const char *species(int f) {
    if (f == 0)
        return "SARDINE";
    if (f == 1)
        return "ANCHOVY";
    if (f == 2)
        return "CLOWNFISH";
    if (f == 3)
        return "PARROTFISH";
    if (f == 4)
        return "SNAPPER";
    if (f == 5)
        return "ANGELFISH";
    if (f == 6)
        return "BUTTERFLYFISH";
    if (f == 7)
        return "MACKEREL";
    if (f == 8)
        return "GROUPER";
    if (f == 9)
        return "BARRACUDA";
    if (f == 10)
        return "MAHI-MAHI";
    if (f == 11)
        return "LIONFISH";
    if (f == 12)
        return "TUNA";
    if (f == 13)
        return "MORAY EEL";
    if (f == 14)
        return "SWORDFISH";
    return "LANTERNFISH";
}
int rotate(int f, int r) {
    U mask = masks[f];
    for (int j = 0; j < r; j++) {
        U z = 0;
        for (int i = 0; i < 16; i++)
            if (mask & (1u << i))
                z |= 1u << ((i % 4) * 4 + 3 - i / 4);
        while (!(z & 0x1111))
            z >>= 1;
        mask = z;
    }
    return mask;
}
int value(int i) { return price[g[i] - 1] * meta[261 + port] / 100; }
void arrange(void) {
    wid = 5 + (G(CAP) > 0) + (G(CAP) > 2);
    high = 4 + (G(CAP) > 1);
    asm_clear(grid, 48, 0);
    total = 0;
    for (int i = CARGO; i < CARGO + 140; i += 4)
        if (g[i] && i != drag) {
            U m = rotate(g[i] - 1, g[i + 2]);
            for (int j = 0; j < 16; j++)
                if (m & (1u << j))
                    grid[g[i + 1] + (j / 4) * 8 + j % 4] = i;
            if (port)
                total += value(i);
        }
}
void inventory(int f) {
    holdfrom = mode == PORT ? PORT : SEA;
    fish = f;
    drag = f < 0 ? 0 : -1;
    rotation = grab = release = 0;
    go(HOLD);
    arrange();
}
int window(void) { return clamp(3 + G(ROD) - fish / 8, 2, 4); }
void reel(void) {
    // Test against the marker on the last completed frame.
    if (key == 32) {
        int n = absval(((angle - targetArc + 16) & 31) - 16);
        if (n <= window()) {
            progress += n <= (G(ROD) == 2 ? 2 : 1) ? 2 : 1;
            sfx = 4;
            if (progress >= 4) {
                if (!ai && !hp) {
                    G(TIMER) = 2700 + rng(1200);
                    hp = meta[260];
                }
                G(CAUGHT)++;
                G(POINTS) = clamp(G(POINTS) + 25, 0, 30000);
                g[SPOTS + spot] = 1250 + rng(950);
                cue = fish >= 8 ? 4 : 3;
                inventory(fish);
                spot = -1;
                return;
            }
            // Half a revolution is equivalent. Move both arcs clear of the hit.
            targetArc = (targetArc + 12 + 4 * rng(3)) & 31;
        } else {
            miss++;
            sfx = 1;
            if (miss >= 3) {
                cue = 5;
                go(SEA);
                return;
            }
        }
    }
    angle = (angle + 1) & 63;
}
void asm_dial(int variant);
void wheel(void) {
    panel(26, 9, 28, 31);
    gold(31, 11, "SPACE ON EITHER ARC");
    asm_dial((window() - 2) * 8 + targetArc / 4);
    priority = 0xf00;
    sprite(40, 320 + sn(angle), 184 + cs(angle));
    gold(35, 21, "REEL IT IN");
    text(35, 25, "MISSES");
    number(43, 25, miss);
    box(32, 35, 16, 1, 3);
    if (progress)
        box(32, 35, progress * 4, 1, 15);
    text(34, 37, "ESC TO CANCEL");
}
void sell(int i) {
    if (g[i]) {
        int v = value(i);
        G(CASH) = clamp(G(CASH) + v, 0, 30000);
        G(EARNED) = clamp(G(EARNED) + v, 0, 30000);
        G(POINTS) = clamp(G(POINTS) + v, 0, 30000);
        g[i] = 0;
        sfx = 4;
    }
}
int costs[8] = {0, 10, 20, 50, 75, 80, 60, 55};
int item(int i) { return i == 3 ? ROD : i == 4 ? ENGINE : i == 5 ? GUN : i == 6 ? CAP : RACK; }
int cost(int i) { return costs[i] * (i < 3 ? 1 : 1 + g[item(i)] * 2); }
int limit(int i) {
    return i == 1   ? G(HULL) >= 5
           : i == 2 ? G(AMMO) >= 3 + G(RACK) * 2
                    : g[item(i)] >= (i == 6 ? 3 : 2);
}
const char *product(int i) {
    if (i == 0)
        return "SELL ALL";
    if (i == 1)
        return "REPAIR +1";
    if (i == 2)
        return "BUY BUOY";
    if (i == 3)
        return "ROD";
    if (i == 4)
        return "ENGINE";
    if (i == 5)
        return "HARPOON";
    if (i == 6)
        return "HOLD";
    if (i == 7)
        return "BUOY RACK";
    return "SAVE GAME";
}
void buy(int i) {
    if (i == 8) {
        save();
        return;
    }
    if (!i) {
        for (int j = CARGO; j < CARGO + 140; j += 4)
            sell(j);
        return;
    }
    if (limit(i) || cost(i) > G(CASH)) {
        sfx = 1;
        return;
    }
    G(CASH) -= cost(i);
    sfx = 4;
    if (i == 1)
        G(HULL)++;
    else if (i == 2)
        G(AMMO)++;
    else
        g[item(i)]++;
}
void market(void) {
    int x = mx / 32 - 3, y = my / 32 - 3;
    int inside = x >= 0 && y >= 0 && x < wid && y < high;
    choice = inside ? grid[y * 8 + x] : 0;
    if (mode == PORT) {
        arrange();
        if (key == 27 || key == 32) {
            go(SEA);
            G(GRACE) = 105;
            return;
        }
        if (key == 9) {
            inventory(-1);
            return;
        }
        if (key == 83)
            buy(8);
        if (key >= 49 && key <= 57)
            buy(key - 49);
        if (click & 1) {
            if (choice)
                sell(choice);
            if (hit(45, 11, 25, 27))
                buy((my / 8 - 11) / 3);
        }
        arrange();
        return;
    }
    if (key == 27 || key == 9 || click & 2) {
        if (drag < 0) {
            release = !release;
            return;
        }
        if (drag) {
            drag = 0;
            arrange();
            return;
        }
        go(holdfrom);
        return;
    }
    if (drag < 0 && (key == 88 || ((click & 1) && hit(47, 30, 18, 3)))) {
        if (release)
            go(SEA);
        else
            release = 1;
        return;
    }
    if (!drag && choice && (click & 1)) {
        drag = choice;
        fish = g[drag] - 1;
        rotation = g[drag + 2];
        grab = y * 8 + x - g[drag + 1];
        arrange();
    }
    if (drag) {
        if (key == 82) {
            rotation = (rotation + 1) & 3;
            grab = 0;
        }
        shape = rotate(fish, rotation);
        x -= grab % 8;
        y -= grab / 8;
        preview = y * 8 + x;
        valid = x >= 0 && y >= 0 && x < wid && y < high;
        for (int j = 0; j < 16 && valid; j++)
            if ((U)shape & (1u << j)) {
                int a = x + j % 4, b = y + j / 4;
                if (a >= wid || b >= high || grid[b * 8 + a])
                    valid = 0;
            }
        if ((drag < 0 && (click & 1)) || (up & 1) || confirm()) {
            if (valid) {
                int i = drag;
                if (i < 0) {
                    i = CARGO;
                    while (i < CARGO + 140 && g[i])
                        i += 4;
                    if (i >= CARGO + 140)
                        return;
                    g[i + 3] = ++G(SERIAL);
                }
                g[i] = fish + 1;
                g[i + 1] = preview;
                g[i + 2] = rotation;
                sfx = 3;
                if (drag < 0)
                    go(SEA);
                drag = 0;
                arrange();
            } else if (drag > 0) {
                drag = 0;
                arrange();
            }
        }
    }
}
void holdview(void) {
    panel(8, 5, 64, 39);
    gold(12, 8, "CARGO");
    number(20, 8, wid);
    text(21, 8, "X");
    number(22, 8, high);
    gold(46, 8, mode == PORT ? "HARBOR MARKET" : "HOLD PAUSED");
    for (int y = 0; y < high; y++)
        for (int x = 0; x < wid; x++) {
            int i = grid[y * 8 + x], a = 12 + x * 4, b = 12 + y * 4;
            box(a, b, 3, 3, i ? 8 + ((g[i] - 1) % 7) : 3);
            if (i) {
                int k = 328 + 4 * (g[i] - 1);
                asm_icon(a, b, k);
            }
        }
    if (choice && g[choice]) {
        gold(12, 34, species(g[choice] - 1));
        if (port) {
            text(12, 36, "OFFER");
            number(20, 36, value(choice));
        }
    }
    if (mode == PORT) {
        text(12, 38, "CLICK FISH TO SELL");
        text(12, 40, "TAB ARRANGE   ESC SAIL");
        for (int i = 0; i < 9; i++) {
            int y = 12 + 3 * i;
            number(45, y, i + 1);
            asm_text(47, y, product(i), hit(45, y - 1, 25, 3) ? 128 : 0);
            if (i == 0)
                number(63, y, total);
            else if (i < 8) {
                if (i >= 3)
                    number(58, y, g[item(i)] + 1);
                if (limit(i))
                    text(63, y, "MAX");
                else
                    number(63, y, cost(i));
            }
        }
        text(46, 40, "DEMAND");
        number(54, 40, meta[261 + port]);
        text(58, 40, "/100");
    } else if (drag) {
        gold(47, 12, species(fish));
        text(47, 14, "VALUE");
        number(54, 14, price[fish]);
        int size = 0;
        for (int j = 0; j < 16; j++)
            if ((U)shape & (1u << j)) {
                size++;
                box(48 + j % 4 * 2, 18 + j / 4 * 2, 2, 2, 9);
                int a = preview % 8 + j % 4, b = preview / 8 + j / 4;
                if (preview >= 0 && a < wid && b < high && hit(12, 12, wid * 4, high * 4))
                    box(12 + a * 4, 12 + b * 4, 3, 3, valid ? 15 : 11);
            }
        number(60, 14, size);
        text(62, 14, "CELLS");
        text(47, 27, "R ROTATE");
        if (drag < 0)
            gold(47, 31, release ? "X CONFIRM RELEASE" : "X RELEASE");
        text(12, 40, "PLACE IN THE GRID");
    } else {
        text(47, 14, "DRAG TO MOVE");
        text(47, 17, "R ROTATES");
        text(47, 20, "TAB TO RETURN");
    }
}
