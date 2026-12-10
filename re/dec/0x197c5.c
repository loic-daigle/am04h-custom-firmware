extern unsigned short g_16a66a;
extern unsigned int g_16a670;

void sub_197c5(unsigned int a0, unsigned int a1, unsigned short *a2, unsigned int a3)
{
    unsigned int v6;  // r3
    unsigned int v7;  // r3
    unsigned int v8;  // r6
    unsigned int v0;  // [bp-0x38]
    unsigned short v1[2];  // [bp-0x34]
    unsigned int v2;  // [bp-0x30]
    unsigned short v3;  // [bp-0x2c], Other Possible Types: unsigned int
    unsigned short v4;  // [bp-0x2a]
    unsigned int v5;  // [bp-0x28]

    wcsncpy(v1, L"  ", 2);
    v2 = 35953;
    v3 = 11796864;
    wcsncpy(v1, L"0 ", 2);
    v3 = 0xbe0000;
    if (a0 != 259)
    {
        a2[7] = g_16a66a;
        sub_14b95(a2, &v0);
        v6 = 692 - (unsigned short)v0 + 2;
        a2[2] = v6;
        a2[3] = 203;
        sub_154e1(g_16a670, a2, 2, v6);
        *(unsigned short *)&v3 = 397;
        sub_192cd("TOPBAR.GPZP", g_16a670, v1, 1);
        sub_19725(a3, g_16a670, v1, 1, v0, *(int *)v1, v2, v3, v5);
        v3 = 405;
        wcsncpy(v1, L"  ", 2);
        v4 = 190;
        if (a1 == 0x100)
            goto LABEL_19903;
LABEL_1985f:
        v8 = g_16a670;
        if (a1 == 0x101)
        {
            sub_191b5(g_16a670, 0x15752c, v1);
        }
        else if (a1 == 258)
        {
            sub_191b5(g_16a670, 0x156d2c, v1);
        }
    }
    else
    {
        a2[7] = 4;
        sub_14b95(a2, &v0);
        v7 = 692 - (unsigned short)v0 + 2;
        a2[2] = v7;
        a2[3] = 203;
        sub_154e1(g_16a670, a2, 2, v7);
        *(unsigned short *)&v3 = 447;
        sub_192cd("TOPBAR.GPZP", g_16a670, v1, 1);
        sub_19725(a3, g_16a670, v1, 1, v0, *(int *)v1, v2, v3, v5);
        v3 = 405;
        wcsncpy(v1, L"  ", 2);
        v4 = 190;
        if (a1 != 0x100)
            goto LABEL_1985f;
LABEL_19903:
        v8 = g_16a670;
        sub_191b5(g_16a670, 0x157d2c, v1);
    }
    v3 = (unsigned short)((int)(48 - (unsigned int)v1) >> 1) + 447;
    v4 = 190;
    sub_191b5(v8, 0x15652c, v1, (a0 != 259 ? 1 : sub_3));
    return;
}
