// Point to the nearest working pier. Test the pier footprint, not the
// island center. Its final plank is 97 pixels south of the collision center.
void navigation(void) {
    int x = 0, y = 0, best = 32767;
    for (int i = 0; i < meta[258]; i++) {
        int *p = meta + 280 + 4 * i;
        // Compare squared distances in map tiles to fit a signed word.
        int dx = (p[0] - px) / 16, dy = (p[1] + 97 - py) / 16;
        int n = dx * dx + dy * dy;
        if (n < best) {
            best = n;
            x = p[0] - camx;
            y = p[1] + 97 - camy;
        }
    }
    if (markedSchool) {
        int i = markedSchool - 1;
        if (g[SPOTS + i])
            markedSchool = 0;
        else {
            priority = 0xe00;
            sprite(40, clamp(meta[400 + 3*i] - camx, 12, 628),
                       clamp(meta[401 + 3*i] - camy - 24, 32, 388));
        }
    }
    if (x >= -15 && x <= 654 && y >= 20 && y - 78 < 400)
        return;
    priority = 0xe00;
    sprite(41, clamp(x, 18, 622), clamp(y, 42, 382));
}

// Foam flows aft along two rays. Four phases per segment, two segments per ray.
void wake(int x, int y) {
    int a = G(DIR) * 4;
    x -= cs(a) / 5;
    y += 9 - sn(a) / 6;
    priority = 0x400;
    for (int sign = -1; sign <= 1; sign += 2) {
        int dir = (G(DIR) + 8 + sign) & 15;
        int base = 64 + 8 * dir + ((age / 4) & 3);
        int u = x + sign * sn(a) / 9, v = y - sign * cs(a) / 9;
        sprite(base, u + cs(dir * 4) * 13 / 64, v + sn(dir * 4) * 13 / 64);
        sprite(base + 4, u + cs(dir * 4) * 39 / 64, v + sn(dir * 4) * 39 / 64);
    }
}
void ocean(void) {
    for (int i = 0; i < meta[261]; i++)
        if (!g[SPOTS + i])
            sprite(24 + ((frame / 9 + i) & 3), meta[400 + 3 * i] - camx, meta[401 + 3 * i] - camy);
    for (int j = 0; j < 3; j++)
        sprite(35 + ((frame / 13 + j) & 1), 280 + sn(frame / 3 + j * 2) * 2 - camx,
               218 + cs(frame / 3 + j * 3) - camy);
    if (level == 6)
        for (int i = 0; i < 2; i++) {
            int t = age + i * 27;
            sprite(30 + ((t / 12) & 1), 380 + (t & 511) - camx, 452 + i * 29 + sn(t/3)/5 - camy);
        }
    if (level == 7)
        for (int i = 0; i < 3; i++) {
            int j = 400 + 3 * (3 + i * 5);
            if (!(G(SALVAGE) & (1 << i)))
                sprite(30 + ((age/16) & 1), meta[j] - camx, meta[j+1] - camy + sn(age/2)/20);
        }
    int sailing = !surfLost && (level < 4 || level == 6);
    mirror(3, sailing ? 24 : -1, surfX - camx, surfY - camy + 17);
    if (sailing)
        sprite(28, surfX - camx, surfY - camy);
    else if (surfLost > 150 && level < 4)
        sprite(29, surfX - camx, surfY - camy);
    int x = 660 + cs(age / 13), y = 304 + sn(age / 13) / 2;
    sprite(8, x - camx, y - camy);
    mirror(2, 8, x - camx, y - camy + 15);
    if ((level == 4 || level == 5 || level == 8) && (!ai || hp)) {
        for (int j = 0; j < 12; j++)
            sprite(39, (j * 119 + 8192 - frame % 4096 * 2) % 640, (frame % 512 * 5 + j * 83) % 400);
    }
}
void monster(void) {
    int x = bx - camx, y = by - camy;
    int art = 16 + head;
    if (level == 5)
        art = 16 + (ai == 4);
    if (!ai || ai == 5 || (!hp && !ending) || (level == 4 && ai < 3)) {
        mirror(1, -1, 0, 0);
        if (ai && ai != 5 && hp)
            sprite(29, x, y);
        return;
    }
    if (level == 5) {
        for (int i = 0; i < 6; i++) {
            int a = frame / 2 + i * 11;
            int u = x + (i < 3 ? -1 : 1) * (38 + 18 * (i % 3)), v = y + sn(a) / 3;
            if (!hp)
                v += 210 - ending;
            sprite(30 + ((frame / 12 + i) & 1), u, v);
        }
        if (ai == 3) {
            sprite(31, wx - camx, wy - camy);
            sprite(37, wx - camx, wy - camy);
        }
    }
    if (level == 9 && ai == 3)
        sprite(37, wx - camx, wy - camy);
    if (level == 4)
        for (int i = 1; i < 5; i++)
            sprite(30 + i % 2, x - i * 15, y + sn(frame + i * 9) / 4);
    if (!hp)
        y += (level == 5 ? 210 - ending : 90 - ending) / 2;
    sprite(art, x, y);
    mirror(1, art, x, y + 15);
    if (ai == 2 && hp) {
        sprite(34, G(TX) - camx, G(TY) - camy);
        if (level == 5 || level == 9) {
            int vertical = level == 9 && (G(TURN) & 1);
            for (int i = -2; i <= 2; i++)
                sprite(38, G(TX) + (vertical ? 0 : i * 51) - camx,
                       G(TY) + (vertical ? i * 51 : 0) - camy);
        }
    }
    if (flash || !hp)
        sprite(37, x + sn(frame * 4) / 3, y + cs(frame * 3) / 3);
}
void hud(void) {
    box(0, 0, 80, 3, 1);
    text(1, 1, "HULL");
    for (int j = 0; j < 5; j++)
        box(6 + j * 2, 1, 1, 1, j < G(HULL) ? (G(COOL) ? 11 : 15) : 3);
    text(17, 1, "$");
    number(18, 1, G(CASH));
    text(25, 1, "BUOYS");
    number(31, 1, G(AMMO));
    text(34, 1, "GUN");
    box(38, 1, 8, 1, 3);
    int ready = 8 - G(RELOAD) / 8;
    if (ready)
        box(38, 1, ready, 1, G(RELOAD) ? 9 : 15);
    if (ai && hp) {
        gold(49, 1, beast());
        number(62, 1, hp);
        box(66, 1, 12, 1, 3);
        box(66, 1, 1 + 11 * hp / meta[260], 1, 11);
    } else
        gold(50, 1, name(level));
    if (mode == SEA && G(TIMER) && !port) {
        text(66, 4, "HUNT IN");
        number(74, 4, (G(TIMER) + 59) / 60);
    }
    if (ending && mode == SEA) {
        gold(31, 46, "HUNTER DEFEATED");
        return;
    }
    if (notice < 0 && mode != SEA)
        gold(26, 46, "SAVE UNAVAILABLE");
    else if (notice > 0 && mode != SEA)
        gold(29, 46, "CHECKPOINT SAVED");
    else if (mode == SEA) {
        if (port)
            gold(32, 46, "SPACE  DOCK");
        else if (ai && !hp)
            gold(20, 46, "ENTER  DEPART    OR RETURN TO HARBOR");
        else if (ai && G(GRACE))
            text(31, 46, "LEAVING REFUGE");
        else if (ai == 5)
            gold(31, 46, "DIVED! WATCH THE SEA");
        else if (ai == 2)
            gold(29, 46, level == 9 ? (G(TURN) & 1 ? "MOVE SIDEWAYS!" : "MOVE UP OR DOWN!") :
                        level == 8 ? "WAKE LOCK! TURN NOW" : level == 6 ? "MAKO RUSH!" :
                        level == 5 ? "SWEEP! MOVE UP OR DOWN" : "DIVE CLEAR!");
        else if (ai && level == 9)
            gold(30, 46, ai == 4 ? "FIRE AT THE CROWN" : "ARMORED");
        else if (ai && level == 7 && ai == 3)
            gold(30, 46, "IRONJAW ARMORED");
        else if (ai && level == 5)
            gold(30, 46, ai == 4 ? "FIRE AT THE HEART" : "ARMORED");
        else if (ai && level == 4 && ai < 3)
            gold(32, 46, "SUBMERGED");
        else if (!ai && spot >= 0)
            gold(30, 46, "SPACE  FISH HERE");
    }
}
void scene(void) {
    int x = px - camx, y = py - camy;
    if (mode == SEA)
        navigation();
    priority = 0x500;
    monster();
    priority = 0x700;
    int bob = sn(frame / 2) / 25;
    if (G(VX) || G(VY))
        wake(x, y);
    priority = 0x700;
    if (mode == SINK) {
        y += (170 - ending) / 2;
        sprite(29, x, py - camy + 11);
    }
    if (mode != SINK || ending > 50)
        sprite(G(DIR), x, y + bob);
    mirror(0, G(DIR), x, y + 15);
    if (shot) {
        sprite(38, (sx >> 3) - camx, (sy >> 3) - camy);
        sprite(38, ((sx - 2 * dx) >> 3) - camx, ((sy - 2 * dy) >> 3) - camy);
    }
    if (burst)
        sprite(37, ex - camx, ey - camy);
    for (int i = MINES; i < MINES + 72; i += 3)
        if (g[i])
            sprite(g[i + 2] ? 32 : 33, g[i] - camx, g[i + 1] - camy);
    priority = 0x300;
    ocean();

    hud();
}
