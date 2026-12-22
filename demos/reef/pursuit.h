// Core 1 searches from the boat back to the hunter. Each visited cell points
// to its next waypoint, so following the route needs no second traversal.
int nextCell[1000], pending[1000], front, tail, waypoint;
int exits(int i) { return ((U)meta[740 + i / 4] >> (4 * (i & 3))) & 15; }
int cellX(int i) { return i % 40 * 64 + 32; }
int cellY(int i) { return i / 40 * 64 + 32; }
int nearestCell(int x, int y) {
    int best = 200, result = -1;
    for (int row = y / 64 - 1; row <= y / 64 + 1; row++) {
        for (int col = x / 64 - 1; col <= x / 64 + 1; col++) {
            if (row < 0 || row >= 25 || col < 0 || col >= 40)
                continue;
            int i = row * 40 + col;
            int n = dist(cellX(i) - x, cellY(i) - y);
            if (n < best && exits(i) && openSea((x + cellX(i)) / 2, (y + cellY(i)) / 2)) {
                result = i;
                best = n;
            }
        }
    }
    return result;
}
void plan(void) {
    int goal = nearestCell(px, py);
    waypoint = nearestCell(bx, by);
    if (goal < 0 || waypoint < 0)
        return;
    asm_clear(nextCell, 1000, -1);
    nextCell[goal] = goal;
    pending[0] = goal;
    front = 0;
    tail = 1;
    routing = 1;
}
void visit(int from, int to) {
    if (nextCell[to] < 0) {
        nextCell[to] = from;
        pending[tail++] = to;
    }
}
void follow(void) {
    for (int j = 0; j < 12 && nextCell[waypoint] < 0 && front < tail; j++) {
        int i = pending[front++], mask = exits(i);
        if (mask & 1)
            visit(i, i + 1);
        if (mask & 2)
            visit(i, i + 40);
        if (mask & 4)
            visit(i, i - 1);
        if (mask & 8)
            visit(i, i - 40);
    }
    int x = cellX(waypoint), y = cellY(waypoint);
    if (dist(x - bx, y - by) <= 3) {
        if (nextCell[waypoint] < 0)
            return;
        if (nextCell[waypoint] == waypoint ||
            dist(px - cellX(pending[0]), py - cellY(pending[0])) > 160) {
            routing = 0;
            return;
        }
        waypoint = nextCell[waypoint];
        x = cellX(waypoint);
        y = cellY(waypoint);
    }
    moveEnemy(x, y, level == 1 ? 2 : 3);
}
// Look ahead along the pursuit line. Avoid winding up a charge through land.
int clearRun(int n) {
    int dx = px - bx, dy = py - by;
    // Bound both factors so the projection fits a signed 16-bit product.
    while (n > 176) {
        dx = dx / 2;
        dy = dy / 2;
        n = n / 2;
    }
    for (int d = 12; d < n; d += 16) {
        if (!openSea(bx + dx * d / n, by + dy * d / n))
            return 0;
    }
    return 1;
}
