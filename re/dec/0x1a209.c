extern unsigned short g_16a668;
extern int g_16a670;
extern int g_16a678;

int sub_1a209(unsigned int a0, unsigned int a1)
{
    int v17;  // r0
    unsigned int v26;  // r2
    unsigned short v27;  // r3
    unsigned int v28;  // r10
    int v29;  // r5
    int v18;  // r0
    int v19;  // r0
    unsigned short v20;  // lr
    unsigned short v21;  // r2
    unsigned int v22;  // r5
    unsigned short v23;  // r5
    unsigned int i;  // r5
    unsigned int v25;  // r0
    unsigned short v0;  // [bp-0x44]
    unsigned short v1;  // [bp-0x42]
    unsigned short v2;  // [bp-0x40]
    unsigned short v3;  // [bp-0x3e]
    unsigned int v4;  // [bp-0x3c]
    unsigned short v5;  // [bp-0x38]
    unsigned short v6;  // [bp-0x36]
    unsigned int v7;  // [bp-0x34], Other Possible Types: unsigned short
    unsigned int v8;  // [bp-0x32]
    unsigned int v9;  // [bp-0x30], Other Possible Types: unsigned short
    unsigned short v10;  // [bp-0x2e]
    int v11;  // [bp-0x2c], Other Possible Types: unsigned int
    int v12;  // [bp-0x2a]
    unsigned int node;  // [bp-0x28], Other Possible Types: unsigned short
    unsigned int iter;  // [bp-0x26], Other Possible Types: unsigned short
    unsigned int v15;  // [bp-0x24]

    v7 = 0;
    v9 = 0;
    v11 = 0;
    node = 0;
    v15 = 0;
    v4 = 35953;
    v2 = 0x100;
    v3 = 160;
    v5 = 439;
    v6 = 226;
    if (!g_16a678)
    {
        g_16a678 = sub_6c91(1482220);
        v17 = sub_19289(2, g_16a670, &v2, 1);
        v18 = sub_5c8d(v17, g_16a670, &v2, 1);
        sub_4628d(g_16a678, g_16a670, v18);
    }
    else
    {
        v19 = sub_5c8d();
        sub_4628d(g_16a670, g_16a678, v19);
    }
    v6 = v20;
    v2 = 216;
    v3 = 32;
    v5 = 459;
    sub_192cd();
    v8 = 0;
    v11 = 0x400;
    v12 = 600;
    v7 = 0xffff;
    if (!*(char *)1484390)
    {
        iter = 0;
        v21 = (unsigned short)a0 & 252;
        v22 = *0x16a667 - v21 & 0xffff;
        node = v21;
    }
    else
    {
        v23 = (unsigned short)a0 & 252;
        node = (sub_1248d(0x400, 600, *0x16a666, "`") & 0xffff) - 1;
        iter = *0x16a666 + v23;
        v22 = *0x16a667 - v23 & 0xffff;
    }
    i = (4 <= v22 ? 4 : v22);
    v25 = sub_14b95(&v7, &v0);
    v26 = g_16a668;
    v9 = (unsigned short)((int)(0x100 - v0) >> 1) + 439;
    v27 = (int)(40 - v1) >> 1;
    if (g_16a668 - 113 > 1)
    {
        v10 = v27 + 226;
        if (!i)
            goto LABEL_1a3b1;
    }
    else
    {
        v10 = v27 + 306;
        if (!i)
            goto LABEL_1a3e3;
    }
    v28 = 0;
    do
    {
        v7 = (v28 == (a0 & 3) ? 31 : 0xffff);
        sub_154e1(g_16a670, &v7, 2, v7);
        if (*(char *)1484390)
            iter += 1;
        else
            node += 1;
        v25 = sub_14b95(&v7, &v0);
        v28 += 1;
        v9 = (unsigned short)((int)(0x100 - v0) >> 1) + 439;
        v10 += 40;
    } while (i > (v28 & 0xffff));
    v26 = g_16a668;
    if (g_16a668 - 113 <= 1)
    {
LABEL_1a3e3:
        v7 = 0xffff;
        iter = (v26 != 114 ? 134 : 131);
        sub_14b95(&v7, &v0);
        v9 = (unsigned short)((int)(0x100 - v0) >> 1) + 439;
        v10 = (unsigned short)((int)(40 - v1) >> 1) + 226;
        v29 = 2;
        while (1)
        {
            sub_154e1(g_16a670, &v7, 2);
            if (*(char *)1484390)
                iter += 1;
            else
                node += 1;
            v25 = sub_14b95(&v7, &v0);
            v9 = (unsigned short)((int)(0x100 - v0) >> 1) + 439;
            v10 += v1;
            if (v29 == 1)
                break;
            v29 = 1;
        }
    }
LABEL_1a3b1:
    if (a1)
        v25 = (unsigned int)sub_19b59();
    return v25;
}
