/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2027 delirioux */
/* app/qr.c: "qr_test TEXT FILE.pbm" draws one for a reader to check; without arguments, every length is made */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "qr.c"
int main(int c, char **v)
{
    static uint8_t t[500];
    uint32_t i;
    if (c == 3) {
        FILE *f = fopen(v[2], "w");
        int x, y, q = 4, k = 4;
        if (!qr_make((const uint8_t *)v[1], (uint32_t)strlen(v[1])))
            return 1;
        fprintf(f, "P1 %d %d\n", (qr_n + 2 * q) * k, (qr_n + 2 * q) * k);
        for (y = 0; y < (qr_n + 2 * q) * k; y++)
            for (x = 0; x < (qr_n + 2 * q) * k; x++) {
                int a = x / k - q, b = y / k - q;
                fprintf(f, "%d ", a >= 0 && b >= 0 && a < qr_n && b < qr_n && (qr_m[b][a] & 1));
            }
        fclose(f);
        return 0;
    }
    memset(t, 'x', sizeof t);
    for (i = 0; i <= 425u; i++)
        if (!qr_make(t, i)) {
            printf("FAIL %u\n", i);
            return 1;
        }
    if (qr_make(t, 426)) {
        puts("FAIL: 426 fits");
        return 1;
    }
    puts("  ok qr");
    return 0;
}
