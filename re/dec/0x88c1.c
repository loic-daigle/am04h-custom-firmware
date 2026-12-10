typedef struct st_88c1_0 {
    char padding_0[8];
    unsigned int field_8;
    char padding_c[4];
    int field_10;
    char padding_14[12];
    unsigned int field_20;
    char padding_24[48];
    int field_54;
    char padding_58[4];
    int field_5c;
    char padding_60[1482388];
    unsigned int field_169ef4;
} st_88c1_0;

extern unsigned int g_120754;
extern unsigned int g_120768;
extern char g_169ec8;
extern unsigned int g_169fe4;
extern unsigned int g_16a028;
extern unsigned int g_d0500240;
extern unsigned int g_d0800228;

void sub_88c1(unsigned int idx, unsigned int a1, unsigned int a2, int a3, unsigned int a4, int a5, int a6, unsigned int a7, unsigned int a8, unsigned int a9, unsigned int a10, unsigned int a11, unsigned int a12, unsigned int a13, unsigned int a14, unsigned int a15, unsigned int a16, unsigned int a17, unsigned int a18, unsigned int a19, unsigned int a20, unsigned int a21, unsigned int a22, unsigned int a23, unsigned int a24, unsigned int a25, unsigned int a26, unsigned int a27)
{
    unsigned int v9;  // r4
    int v10;  // r11
    unsigned int v11;  // r3
    st_88c1_0 *v12;  // r10
    int v13;  // r9
    int v14;  // r10
    st_88c1_0 *v15;  // r11
    st_88c1_0 *v0;  // [bp-0x50], Other Possible Types: unsigned int
    st_88c1_0 *v1;  // [bp-0x4c]
    int v2;  // [bp-0x48], Other Possible Types: unsigned int
    unsigned int v3;  // [bp-0x44]
    unsigned int v4;  // [bp-0x3c]
    char v5;  // [bp-0x31]
    unsigned int v6;  // [bp-0x30]
    unsigned short v7;  // [bp-0x2c]
    char *v8;  // [bp-0x8]

    v8 = &a4;
    v5 = 0;
    sub_5d01();
    g_120754 = 0x400;
    g_120768 = 600;
    if (!a1)
    {
        v1 = idx * 4;
        *(unsigned int *)&v1->padding_60[1482368] = 0;
        *(unsigned int *)&v1->padding_60[0x120700] = 1;
        g_d0800228 = g_d0800228 | 128;
        goto LABEL_8903;
    }
    else if (a1 != 1)
    {
        v1 = idx * 4;
LABEL_8903:
        v10 = *0x16e5b0;
        v2 = *0x16e5ac;
        v9 = 0;
        v3 = *(int *)0x16e5ac * 0x10000;
        v0 = 0;
    }
    else
    {
        v1 = idx * 4;
        *(unsigned int *)&v1->padding_60[1482368] = 0;
        *(unsigned int *)&v1->padding_60[0x120700] = 2;
        g_d0500240 = g_d0500240 | 0x1000000;
        v3 = 0x2b00000;
        v9 = 1;
        v0 = 1;
        v10 = 240;
        v2 = 688;
    }
    v11 = v0 * 4;
    *(unsigned int *)(1482400 + v11 + 24) = 0;
    v4 = v11;
    v12 = &v1->padding_60[1482304];
    v12->field_54 = a5;
    *(unsigned int *)(v4 + 1181528) = idx;
    v12->field_5c = a6;
    v12->field_8 = a4;
    v12->field_10 = a3;
    v12->field_20 = a2;
    sub_266dd("==layer=%d,pos_x=%d,pos_y=%d,disp_w=%d,disp_h=%d==\r\n", idx, a3, a4, a5, a6);
    sub_266dd("==scalerHeight=%d,FRONT_SENSOR_HEIGHT=%d==\r\n", v10, 1088);
    v13 = v3 / (unsigned int)v12->field_54;
    switch (v2)
    {
    case 1920:
        if (v10 != 1088)
            goto LABEL_8989;
        sub_266dd("000\r\n");
        v14 = 0x4400000 / (unsigned int)(v12->field_5c + 8);
        break;
    case 1280:
        if (v10 != 720)
            goto LABEL_8989;
        sub_266dd("000\r\n");
        v14 = 0x2d00000 / (unsigned int)v12->field_5c;
        v13 = v3 / (unsigned int)(v12->field_54 - 8);
        break;
    default:
LABEL_8989:
        sub_266dd("111\r\n");
        v14 = (unsigned int)(v10 * 0x4000) / 205;
        break;
    }
    if (!idx && (g_169ec8 = 0, sub_5d01() == 1 && (unsigned int)a6 > 600))
    {
        g_169ec8 = 1;
    }
    else if (!g_169ec8)
    {
        goto LABEL_89b5;
    }
    g_120754 = ((unsigned int)(*(int *)0x16e5ac) >> 5) * 16;
LABEL_89b5:
    if (!v0 && *(int *)0x169fe8)
        sub_55125(v0, &v5);
    sub_266dd("bypassMode=%d\r\n", v5);
    if (v5)
    {
        v0 = &v1->padding_60[1482304];
        sub_54a99(v9, v2, v10, v0);
        sub_54b99(v9, v0->field_5c, 0, v0);
        sub_54abd(v9, v13, v0->field_54, v14, v0->field_5c);
        if ((unsigned int)v13 > 0x10000)
        {
            v6 = 0x6050100;
            v7 = 1029;
            sub_5500d(v9, &v6);
        }
        sub_54af9(v9, 0);
        sub_54b15(v9, 0);
        sub_54b31(v9, 0x50000000);
        sub_54b65(v9, 0x50000000);
        sub_54c4d(v9, 4);
        sub_54d79(v9, 0x400 - v1->field_169ef4);
        sub_550a5(v9, 2);
        sub_54fc5(v9, *(int *)(538976 + v4 + 16), v4, 538976 + v4);
        *(unsigned int *)(1482400 + idx * 4) = 1;
        return;
    }
    else
    {
        v3 = 0;
        sub_54a21(v9);
        sub_54da9(v9, 1, 0x8080);
        sub_54a99(v9, v2, v10);
        sub_54c75(v9, v0);
        v15 = &v1->padding_60[1482304];
        sub_54c9d(v9, 0x50000000);
        v2 = v3;
        sub_54c15(v9, v3);
        sub_54b99(v9, v15->field_5c, v2, v2);
        sub_54abd(v9, v13, v15->field_54, v14, v15->field_5c);
        if (0x10000 < (unsigned int)v13)
        {
            v6 = 0x6050100;
            v7 = 1029;
            sub_5500d(v9, &v6);
        }
        sub_54af9(v9, 0);
        sub_54b15(v9, 0);
        sub_54b31(v9, 0x50000000);
        sub_54b65(v9, 0x50000000);
        sub_54c4d(v9, 4);
        sub_54bed(v9, 0x37ff);
        sub_54fc5(v9, *(int *)(538976 + v4 + 16), v4, 538976 + v4);
        sub_54d79(v9, 0x400 - v1->field_169ef4);
        *(unsigned int *)(1482400 + idx * 4) = 1;
        if (v0)
        {
            g_16a028 = 1;
        }
        else
        {
            g_169fe4 = 1;
            sub_36061(sub_a065);
        }
        return;
    }
}
