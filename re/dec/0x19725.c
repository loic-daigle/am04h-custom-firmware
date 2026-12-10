extern int g_16a670;

void sub_19725(unsigned int a0, unsigned int a1, unsigned int a2, unsigned int a3, unsigned int a4, unsigned int a5, unsigned int a6, unsigned int a7, unsigned int a8)
{
    unsigned short v0[2];  // [bp-0x24]
    unsigned int v1;  // [bp-0x20]
    unsigned int v2;  // [bp-0x1c], Other Possible Types: unsigned short
    unsigned short v3;  // [bp-0x1a]

    wcsncpy(v0, L"  ", 2);
    v1 = 35953;
    v2 = 0;
    wcsncpy(v0, L"@ ", 2);
    v2 = 397;
    v3 = 386;
    sub_191b5(g_16a670, 0x14752c, v0, 1);
    v2 = 527;
    wcsncpy(v0, L"  ", 2);
    v3 = 386;
    sub_191b5(g_16a670, 0x146d2c, v0, 1);
    v2 = 547;
    sub_191b5(g_16a670, 0x14652c, v0, 1);
    v2 = 599;
    sub_191b5(g_16a670, 0x144d2c, v0, 1);
    return;
}
