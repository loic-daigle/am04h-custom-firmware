extern int g_16a670;

void sub_1a649(void)
{
    char v0;  // [bp-0x44], Other Possible Types: unsigned short
    unsigned short v1;  // [bp-0x42]
    unsigned short v2;  // [bp-0x40]
    unsigned short v3;  // [bp-0x3e]
    unsigned int v4;  // [bp-0x3c]
    unsigned short v5;  // [bp-0x38]
    unsigned short v6;  // [bp-0x36]
    unsigned int v7;  // [bp-0x34], Other Possible Types: unsigned short
    unsigned int v8;  // [bp-0x30], Other Possible Types: unsigned short
    unsigned short v9;  // [bp-0x2e]
    int v10;  // [bp-0x2c]
    int v11;  // [bp-0x2a]
    unsigned int v12;  // [bp-0x28], Other Possible Types: unsigned short
    int v13;  // [bp-0x26]
    unsigned int v14;  // [bp-0x24]

    v12 = 0;
    v11 = 600;
    v7 = 0;
    v8 = 0;
    v14 = 0;
    v10 = 0x400;
    v13 = 155;
    v12 = (sub_1248d(155, 0x400, 600, 0) & 0xffff) - 1;
    sub_14b95(&v7, &v0);
    v4 = 35953;
    v2 = 216;
    v8 = (int)(0x400 - v0) >> 1;
    v9 = (int)(600 - v1) >> 1;
    v7 = 0xffff;
    v5 = 404;
    v6 = 228;
    v3 = 144;
    sub_192cd("INSERTSDC.GPZP", g_16a670, &v2, 1);
    sub_154e1(g_16a670, &v7, 2);
    sub_19b59();
    return;
}
