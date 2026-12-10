typedef struct st_19ee1_0 {
    short field_0;
    char padding_2[6];
    char field_8;
    char padding_9[1];
    unsigned int field_a;
} st_19ee1_0;

extern unsigned int g_16a66c;
extern int g_16a670;

void sub_19ee1(unsigned int a0, unsigned int a1, char *a2, st_19ee1_0 *a3)
{
    unsigned int v15;  // r4
    unsigned int v16;  // r0
    unsigned int v25;  // r5
    int v26;  // r10
    unsigned int v27;  // r4
    unsigned int v28;  // r11
    unsigned int v29;  // r0
    int v30;  // r0
    unsigned int i;  // r2
    unsigned int v18;  // r4
    unsigned int v19;  // r3
    unsigned int v21;  // r4
    unsigned int v22;  // r0
    unsigned int j;  // r3
    unsigned int v24;  // r4
    unsigned int v0;  // [bp-0x54]
    unsigned int v1;  // [bp-0x50]
    unsigned int v2;  // [bp-0x4c]
    char v3;  // [bp-0x48]
    unsigned int v4;  // [bp-0x44]
    int v5;  // [bp-0x40]
    int v6;  // [bp-0x3c]
    char v7;  // [bp-0x3a]
    char v8;  // [bp-0x39]
    int v9;  // [bp-0x38]
    int v10;  // [bp-0x36]
    int v11;  // [bp-0x34]
    int v12;  // [bp-0x32]
    unsigned int v13;  // [bp-0x30]
    unsigned int v14;  // [bp-0x2c]

    if ((a3->padding_9)[1] != 2 || sub_1360d() == 0xff)
    {
        v15 = g_16a66c;
        v16 = sub_5c8d();
        if (v16 > sub_3)
        {
            i = 0;
            do
            {
                i += 1;
                v18 = v15 + 4;
                *(unsigned int *)v15 = 0;
                v15 = v18;
            } while (i != v16 >> 2);
        }
        if ((a3->padding_9)[1] == sub_3)
            sub_5a1ad(a3->field_0);
        sub_1d9(*0x1942a8, "s", 0, 0, 0);
    }
    else
    {
        v19 = a3->field_8;
        if (v19 != 8)
        {
            if ((v19 == 10 ? sub_138dd(a3, g_16a66c) : v19 == sub_3 ? sub_137c1() : sub_13669()))
            {
                v21 = g_16a66c;
                v22 = sub_5c8d();
                if (v22 > sub_3)
                {
                    j = 0;
                    do
                    {
                        j += 1;
                        v24 = v21 + 4;
                        *(unsigned int *)v21 = 295965092;
                        v21 = v24;
                    } while (j != v22 >> 2);
                }
            }
            sub_5a1ad(a3->field_0);
        }
        else
        {
            v25 = sub_457bd("AUDIO_REC_BG.JPG") & 0xffff;
            if (v25 != 0xffff)
            {
                v26 = sub_45849(v25);
                v27 = sub_454fd(v26);
                if (!v27)
                {
                    sub_266dd("State browser allocate jpeg input buffer fail.[%d]\r\n", v26);
                    return;
                }
                v28 = sub_45ac5(v25, v27, v26);
                if (v28)
                {
                    sub_266dd("Failed to read resource_header in ap_startup_init\r\n");
                    sub_45659(v27);
                    return;
                }
                v5 = v26;
                v4 = v27;
                v8 = v28;
                v14 = g_16a66c;
                v6 = 1;
                v7 = 16;
                v13 = 0x8080;
                v9 = 0x400;
                v11 = 0x400;
                v10 = 600;
                v12 = 600;
                v29 = v27;
                if (sub_13f81(&v3, 0x400, 600, g_16a66c) == 0xffffffff)
                {
                    sub_45659(v29);
                    sub_266dd("State browser decode AUDIO_REC_BG.jpeg file fail.\r\n");
                    return;
                }
                sub_45659(v29);
                sub_5a1ad(a3->field_0);
                sub_1d9(*0x1942a8, "s", v8, v8, v8);
            }
            else
            {
                sub_266dd("Failed to nv_open browser decode AUDIO_REC_BG.jpg!\r\n");
            }
        }
    }
    v0 = 15728960;
    v1 = 35953;
    v2 = 11796864;
    v30 = sub_5c8d(sub_1925d(g_16a66c, &v0, 1, &v0), &v0, 1, &v0);
    sub_4628d(g_16a670, g_16a66c, v30);
    sub_19b8d(a0, a1, a2);
    return;
}
