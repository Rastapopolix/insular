/* The four knobs' boxes in a row, 120 cells across, a knob every 30: Tessera's rule. A word has a clear cell to each side of it, always, and two boxes never touch. A box is 27
 * wide, 33 for five letters; where two are too close one narrows toward its word, or the row moves over. The same file in Strofa, Achuma, Carpincho, Ferric and Insular: change it in all five.
 * n: how wide each word is, in cells, 0 a knob that isn't there; box: 1 a choice, 0 a dial (its ring is 15 wide and stays where it is). Answers each one's x and width */
static void row_fit(const int *n, const char *box, int *x, int *w)
{
    int i, k, p;
    for (i = 0; i < 4; i++) { w[i] = !box[i] ? 15 : n[i] + 4 < 27 ? 27 : n[i] + 4; x[i] = 15 + 30 * i - w[i] / 2; if (x[i] < 0) x[i] = 0; if (x[i] > 120 - w[i]) x[i] = 120 - w[i]; }
    for (p = 0; p < 12; p++) for (i = 0; i < 3; i++) {
        if (!n[i]) continue;
        for (k = i + 1; k < 3 && !n[k]; k++) ;
        while (n[k] && x[k] - x[i] - w[i] < 2) {
            if (box[i] && w[i] >= n[i] + 6 && (!box[k] || w[i] - n[i] >= w[k] - n[k])) { x[i]++; w[i] -= 2; }
            else if (box[k] && w[k] >= n[k] + 6) { x[k]++; w[k] -= 2; }
            else if (box[k] && x[k] + w[k] < 120 && p < 6) x[k]++;
            else if (box[i] && x[i] > 0) x[i]--;
            else break;
        }
    }
}
