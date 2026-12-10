extern unsigned short g_16a668;
extern unsigned int g_16a66c;
extern unsigned int g_16a670;
extern char g_16a674;
extern unsigned int g_16a677;
extern char g_16a683;
extern char g_16a684;
extern unsigned int g_16a688;
extern unsigned int g_16a68c;
extern unsigned int g_16a690;
extern unsigned int g_16a694;
extern unsigned int g_194234;

void sub_19c69(unsigned int a0, unsigned int a1, char *a2)
{
    unsigned int v16;  // r5
    unsigned int v17;  // r0
    int v18;  // r0
    unsigned int v19;  // r8
    int v20;  // r10
    unsigned int v21;  // r9
    int v22;  // r0
    int v23;  // r0
    unsigned int v0;  // [bp-0x54]
    unsigned int v1;  // [bp-0x50]
    unsigned int v2;  // [bp-0x4c]
    char v3;  // [bp-0x48], Other Possible Types: unsigned int, unsigned short
    unsigned int v4;  // [bp-0x44]
    int v5;  // [bp-0x40], Other Possible Types: unsigned int
    int v6;  // [bp-0x3e]
    unsigned int v7;  // [bp-0x3c]
    char v8;  // [bp-0x3a]
    char v9;  // [bp-0x39]
    int v10;  // [bp-0x38], Other Possible Types: unsigned int
    unsigned short v11;  // [bp-0x36]
    int v12;  // [bp-0x34]
    unsigned short v13;  // [bp-0x32]
    int v14;  // [bp-0x30]
    unsigned int v15;  // [bp-0x2c]

    v16 = a0 & 0x1ff;
    *(char *)&g_16a677 = 1;
    g_16a670 = sub_6c91(1482220);
    if (g_16a670)
    {
        if (v16 == 258)
            goto LABEL_19d0f;
LABEL_19c8f:
        switch (v16)
        {
        case 262:
            g_16a66c = sub_6c91(1482220);
            if (!g_16a66c)
                sub_266dd("State setting allocate browse frame buffer fail.\r\n");
            *(char *)&g_194234 = 1;
            v19 = sub_457bd("AUDIO_REC_BG.JPG") & 0xffff;
            if (v19 != 0xffff)
            {
                v20 = sub_45849(v19);
                v21 = sub_454fd(v20);
                if (v21)
                {
                    if (sub_45ac5(v19, v21, v20))
                        sub_266dd("Failed to read resource_header in ap_audio_record_init\r\n");
                    v11 = 600;
                    v13 = 600;
                    v4 = v21;
                    v5 = v20;
                    v7 = 1;
                    v8 = 16;
                    v9 = 0;
                    v14 = 0x8080;
                    v10 = 0x400;
                    v12 = 0x400;
                    v15 = g_16a66c;
                    if (sub_13f81(&v3, 0x400, 0x8080, g_16a66c) == 0xffffffff)
                        sub_266dd("State audio record decode jpeg file fail.\r\n");
                    sub_45659(v21);
                    break;
                }
                else
                {
                    sub_266dd("State audio record allocate jpeg input buffer fail.[%d]\r\n", v20);
                    break;
                }
            }
            else
            {
                v22 = sub_5c8d();
                sub_462d9(g_16a66c, 80, v22);
                break;
            }
        case 256: case 257:
            *(char *)&g_194234 = 1;
            v17 = sub_6c91(1482220);
            g_16a66c = v17;
            v18 = sub_5c8d(sub_5d01(g_16a66c));
            sub_4628d(v17, *0xd050033c, v18);
            break;
        default:
            goto LABEL_19c9f;
        }
LABEL_19c9f:
        g_16a688 = sub_18ce9;
        g_16a690 = sub_18d11;
        g_16a694 = sub_18d25;
        g_16a668 = 0;
        g_16a68c = sub_18cfd;
        sub_18d35(sub_18cfd, sub_18d11, sub_18d25, 0);
        v0 = 15728960;
        v1 = 35953;
        v2 = 11796864;
        v23 = sub_5c8d(sub_1925d(g_16a66c, &v0, 1, &v0), &v0, 1, &v0);
        sub_4628d(g_16a670, g_16a66c, v23);
        sub_19b8d(v16, a1, a2);
    }
    else
    {
        sub_266dd("State setting allocate frame buffer fail.\r\n");
        if (v16 != 258)
            goto LABEL_19c8f;
LABEL_19d0f:
        *(char *)&g_194234 = 0;
        v0 = 1;
        g_16a66c = sub_6c91(1482220);
        if (!g_16a66c)
        {
            sub_266dd("State setting allocate browse frame buffer fail.\r\n");
        }
        else if (sub_1360d() != 0xff)
        {
            sub_1d9(*0x1942a8, 0x5017, &v0, 4, 0);
        }
        else
        {
            v3 = 0;
            v3 = 0xffff;
            v5 = 0;
            v4 = 0;
            v7 = 0;
            v10 = 0;
            v6 = 4;
            sub_1d9(*0x1941e8, "-", &v3, 20, 0);
        }
        sub_2d61(1623792);
        g_16a688 = sub_18ce9;
        g_16a68c = sub_18cfd;
        g_16a690 = sub_18d11;
        g_16a694 = sub_18d25;
        g_16a668 = 0;
        sub_18d35(sub_18cfd, sub_18d11, sub_18d25, 0);
    }
    g_16a674 = 0;
    g_16a683 = 0;
    g_16a684 = sub_11bb9(0);
    return;
}
