typedef struct st_1a779_0 {
    char padding_0[1];
    char field_1;
} st_1a779_0;

extern char g_16a67c;
extern char g_16a67d;
extern char g_16a67e;

void sub_1a779(int a0, unsigned int a1)
{
    unsigned int v7;  // r6
    unsigned int v8;  // r0
    unsigned int v17;  // r2
    char *v18;  // r1
    char v19;  // r3
    unsigned int v20;  // r1
    unsigned int v21;  // r0
    unsigned int v22;  // r2
    char *v23;  // r10
    char v24;  // r3
    unsigned int v25;  // r1
    char *v26;  // r5
    st_1a779_0 *v9;  // r4
    unsigned int i;  // r1
    unsigned int v28;  // r2
    char *v29;  // r0
    char v30;  // r3
    unsigned int v31;  // r0
    unsigned int v10;  // r2
    char *v11;  // r1
    char v12;  // r3
    unsigned int v13;  // r1
    unsigned int v14;  // r6
    unsigned int v15;  // r0
    st_1a779_0 *v16;  // r4
    unsigned int v0;  // [bp-0x4c]
    unsigned int v1;  // [bp-0x48]
    unsigned int v2;  // [bp-0x44]
    char v3[4];  // [bp-0x40]
    char v4[24];  // [bp-0x3c]
    unsigned short v5;  // [bp-0x24]
    char v6;  // [bp-0x20]

    if (!*(char *)0x16a682)
    {
        v7 = g_16a67c;
        v3 = 808464434;
        strncpy(v4, " / 00 / 00   00 : 00 : 0", 24);
        v5 = 48;
        v0 = 134677250;
        v1 = 303107340;
        v2 = 471537430;
        v8 = sub_1a721(g_16a67d, g_16a67c, 471537430, v3);
        g_16a67e = v8;
        if (a1 != 0xff)
            goto LABEL_1a7cd;
        v9 = 1484412;
        v10 = 0;
        while (1)
        {
            v11 = &(&v6)[2 * v10];
            v12 = v7 / 10;
            v13 = *(v11 - 43);
            v10 += 1;
            v3[*(v11 - 44)] = v12 + 48;
            v3[v13] = (char)v7 + 48 + v12 * 246;
            if (v10 == 6)
                break;
            v7 = v9->field_1;
            v9 = &v9->field_1;
        }
    }
    else if (*0x16a682 != 1)
    {
        if (*0x16a682 != 2)
            return;
        v14 = g_16a67c;
        strncpy(v3, "00 / 00 / 2000   00 : 00 : 0", 28);
        v5 = 48;
        v0 = 0x6050100;
        v1 = 303107340;
        v2 = 471537430;
        v15 = sub_1a721(g_16a67c, g_16a67e, 471537430, v3);
        g_16a67d = v15;
        if (a1 != 0xff)
            goto LABEL_1a7cd;
        v16 = 1484412;
        v17 = 0;
        while (1)
        {
            v18 = &(&v6)[2 * v17];
            v19 = v14 / 10;
            v20 = *(v18 - 43);
            v17 += 1;
            v3[*(v18 - 44)] = v19 + 48;
            v3[v20] = (char)v14 + 48 + v19 * 246;
            if (v17 == 6)
                break;
            v14 = v16->field_1;
            v16 = &v16->field_1;
        }
    }
    else
    {
        strncpy(v3, "00 / 00 / 2000   00 : 00 : 0", 28);
        v5 = 48;
        v0 = 0x6050100;
        v1 = 303107340;
        v2 = 471537430;
        v21 = sub_1a721(g_16a67d, g_16a67e, 471537430, v3);
        g_16a67c = v21;
        if (a1 != 0xff)
        {
LABEL_1a7cd:
            v22 = *(char *)(1484388 + a1 + 24);
            v23 = &(&v6)[2 * a1];
            v24 = v22 / 10;
            v25 = *(v23 - 43);
            v3[*(v23 - 44)] = v24 + 48;
            v3[v25] = (char)v22 + 48 + v24 * 246;
        }
        else
        {
            v26 = 1484412;
            i = 0;
            do
            {
                v28 = *v26;
                v26 += 1;
                v29 = &(&v6)[2 * i];
                v30 = v28 / 10;
                v31 = *(v29 - 43);
                i += 1;
                *(&(&v6)[*(v29 - 44)] - 32) = v30 + 48;
                v3[v31] = (char)v28 + 48 + v30 * 246;
            } while (i != 6);
        }
    }
    sub_7adbd(a0, v3, sub_7acc9(v3));
    return;
}
