extern char g_16a664;
extern char g_16a665;
extern unsigned short g_16a66a;

void sub_1945d(unsigned int a0, unsigned int a1, char *a2, int a3)
{
    unsigned short v16;  // lr
    unsigned int v17;  // r1
    unsigned int v18;  // r3
    unsigned int v19;  // r2
    unsigned int v20;  // r9
    unsigned int v21;  // r9
    unsigned int v0;  // [bp-0x54]
    char v1;  // [bp-0x4c], Other Possible Types: unsigned short
    unsigned short v2;  // [bp-0x48]
    unsigned short v3;  // [bp-0x46]
    unsigned int v4;  // [bp-0x44]
    unsigned int v5;  // [bp-0x40], Other Possible Types: unsigned short
    unsigned int v6;  // [bp-0x3e], Other Possible Types: unsigned short
    unsigned short *v7;  // [bp-0x3c], Other Possible Types: unsigned short
    unsigned short *v8;  // [bp-0x3a]
    unsigned short *v9;  // [bp-0x38], Other Possible Types: unsigned short
    unsigned short v10;  // [bp-0x36]
    unsigned short *v11;  // [bp-0x34], Other Possible Types: int
    int v12;  // [bp-0x32]
    unsigned short *v13;  // [bp-0x30], Other Possible Types: unsigned short
    unsigned short v14;  // [bp-0x2e]
    unsigned short *v15;  // [bp-0x2c]

    v2 = 15728960;
    v4 = 35953;
    v5 = 11796864;
    v7 = 0;
    v9 = 0;
    v11 = 0;
    v13 = 0;
    v15 = 0;
    v11 = 0x400;
    v8 = (unsigned short *)0;
    v12 = 600;
    v13 = (unsigned short)sub_1248d(sub_192cd("BACKGROUND.GPZP", a3, &v2, 1), a3, 0x400, 600) - 1;
    v14 = 156;
    v7 = 0xffff;
    sub_14b95(&v7, &v1);
    v10 = 203;
    v9 = (unsigned short)(692 - v1) + 2;
    sub_154e1(a3, &v7, 2, v9);
    wcsncpy(&v2, L"0 ", 2);
    v6 = 190;
    v0 = 190;
    v5 = 397;
    sub_192cd("TOPBAR.GPZP", a3, &v2, 1);
    v6 = v0;
    v5 = 405;
    wcsncpy(&v2, L"  ", 2);
    sub_191b5(a3, 0x15652c, &v2, sub_3);
    v6 = 386;
    v5 = 527;
    wcsncpy(&v2, L"  ", 2);
    sub_191b5(a3, 0x146d2c, &v2, 1);
    v5 = 547;
    sub_191b5(a3, 0x14652c, &v2, 1);
    v5 = 599;
    sub_191b5(a3, 0x144d2c, &v2, 1);
    v5 = 397;
    v6 = v16;
    v2 = 296;
    v3 = 40;
    sub_192cd("SELECTBAR_LONG.GPZP", a3, &v2, 1);
    v17 = *a2;
    g_16a66a = 156;
    v18 = (v17 & 252) + 138;
    v19 = 138;
    v20 = sub_3;
    v14 = v18;
    g_16a664 = 138;
    g_16a665 = (char)sub_3;
    v9 = 439;
    v10 = 240;
    while (1)
    {
        v7 = (v18 == v19 + v17 ? 31 : 0xffff);
        sub_154e1(a3, &v7, 2, v7);
        v18 = v14 + 1;
        v21 = v20 - 1;
        v14 = v18;
        v10 += 40;
        v9 = 439;
        if (v20 == 1)
            break;
        v19 = g_16a664;
        v17 = *a2;
        v20 = v21;
    }
    sub_8c89(0x62000000, a3);
    return;
}
