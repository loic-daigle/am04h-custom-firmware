extern unsigned int g_16a670;
extern unsigned int g_16a678;

int sub_1a98d(unsigned int a0)
{
    char *v60;  // r5
    unsigned short v72;  // r7
    unsigned short v73;  // r9
    unsigned short v74;  // r6
    unsigned short v75;  // r3
    int v62;  // r0
    int v63;  // r0
    int v64;  // r0
    char *i;  // r3
    char *v66;  // r2
    char *j;  // r3
    unsigned int v0;  // [bp-0xb0]
    unsigned int v1;  // [bp-0xac]
    unsigned short v2;  // [bp-0xa8]
    char v3;  // [bp-0xa6]
    unsigned short v4;  // [bp-0xa4]
    char v5;  // [bp-0xa4]
    char v6;  // [bp-0xa4]
    char v7;  // [bp-0xa4]
    char v8;  // [bp-0xa4]
    char v9;  // [bp-0xa4]
    char v10;  // [bp-0xa4]
    char v11;  // [bp-0xa4]
    char v12;  // [bp-0xa4]
    char v13;  // [bp-0xa3]
    char v14;  // [bp-0xa2]
    char v15;  // [bp-0xa0], Other Possible Types: unsigned int
    char v16;  // [bp-0x9f]
    char v17;  // [bp-0x9e]
    char v18;  // [bp-0x9d]
    char v19;  // [bp-0x9c]
    char v20[6];  // [bp-0x98]
    char v21;  // [bp-0x92]
    unsigned short v22;  // [bp-0x90]
    int v23;  // [bp-0x8e]
    unsigned int v24;  // [bp-0x8c]
    int v25;  // [bp-0x88], Other Possible Types: unsigned short
    int v26;  // [bp-0x86], Other Possible Types: unsigned short
    unsigned int v27;  // [bp-0x84], Other Possible Types: unsigned short
    unsigned short v28;  // [bp-0x82]
    unsigned int v29;  // [bp-0x80]
    unsigned int v30;  // [bp-0x7c], Other Possible Types: unsigned short
    unsigned short iter;  // [bp-0x7a]
    char v32[12];  // [bp-0x78]
    char v33;  // [bp-0x6c]
    char v34[2];  // [bp-0x69]
    char v36;  // [bp-0x5a]
    unsigned short v37;  // [bp-0x58]
    unsigned short v38;  // [bp-0x56]
    unsigned short node;  // [bp-0x54]
    unsigned short v40;  // [bp-0x52]
    unsigned int v41;  // [bp-0x50], Other Possible Types: unsigned short
    unsigned short v42;  // [bp-0x4e]
    char v43[6];  // [bp-0x4c]
    char v45;  // [bp-0x46]
    char v46;  // [bp-0x45]
    char v47;  // [bp-0x43]
    char v48;  // [bp-0x42]
    char v49;  // [bp-0x41]
    char v50;  // [bp-0x40]
    char v51;  // [bp-0x3e]
    char v52;  // [bp-0x3d]
    char v53;  // [bp-0x3c]
    char v54;  // [bp-0x3b]
    char v55[6];  // [bp-0x38]
    char v56;  // [bp-0x32]
    char v57;  // [bp-0x31]
    char v58;  // [bp-0x2d]
    char v59[6];  // [bp-0x2c]

    v27 = 15335744;
    v29 = 35953;
    v30 = 0;
    strncpy(&v34[1], "2000 / 00 / 00", 14);
    v60 = &v32[0];
    strncpy(v32, "00 : 00 : 00", 12);
    strncpy(v20, "/MM/DD", 6);
    v2 = 0x5959;
    v33 = 0;
    v36 = 0;
    v21 = 0;
    v3 = 0;
    v15 = 0x30303030;
    v19 = 0;
    strncpy(&v43[4], "2000 / 00 / 00  ", 16);
    v4 = 0x3030;
    strncpy(v55, " 00 : 00 : 0", 12);
    v59 = (char[6])48;
    v14 = 0;
    v24 = 35953;
    v22 = 0x100;
    v23 = 160;
    v25 = 439;
    v26 = 226;
    if (!g_16a678)
    {
        g_16a678 = sub_6c91(1482220);
        v62 = sub_19289(2, g_16a670, &v22, 1);
        v63 = sub_5c8d(v62, g_16a670, &v22, 1);
        sub_4628d(g_16a678, g_16a670, v63);
    }
    else
    {
        v64 = sub_5c8d(0x100, 160, 439, 226);
        sub_4628d(g_16a670, g_16a678, v64);
    }
    sub_1248d();
    sub_1a779(&v43[4], 0xff);
    i = v43 + sub_3;
    v66 = &v34[0];
    do
    {
        v66[1] = i[1];
        v66 += 1;
        i += 1;
    } while (i != &v54);
    j = &v55[0];
    do
    {
        *v60 = j[1];
        v60 += 1;
        j += 1;
    } while (j != v59);
    if (!*(char *)0x16a682)
    {
        strncpy(v20, "/MM/DD", 6);
        v2 = 0x5959;
    }
    else if (*(char *)0x16a682 == 1)
    {
        strncpy(v20, "/MM/YY", 6);
        v2 = 0x4444;
    }
    else if (*(char *)0x16a682 == 2)
    {
        strncpy(v20, "/DD/YY", 6);
        v2 = 0x4d4d;
    }
    v38 = 0;
    v1 = 0;
    v41 = 0x400;
    v0 = 0x400;
    v43 = (char[6])(char [2])&v34[1];
    v37 = 0xffff;
    v42 = 600;
    node = 490;
    v40 = 251;
    sub_15565(g_16a670, &v37, 2, 0x400, v0, v1);
    node = 501;
    v40 = 296;
    v43 = (char[6])v32;
    sub_15565(g_16a670, &v37, 2);
    node = 523;
    v43 = (char[6])&v2;
    v40 = 341;
    sub_15565(g_16a670, &v37, 2, &v2);
    node += 25;
    v43 = (char[6])_INSERT(CONCAT(v43, 0), 0, v20);
    sub_15565(g_16a670, &v37, 2);
    v38 = v1;
    v41 = v0;
    v42 = 600;
    v37 = 31;
    v24 = 35953;
    v27 = 16;
    v28 = 16;
    if (!*(char *)0x16a682)
    {
        if (!a0)
        {
            wcsncpy(&v22, L"@ ", 2);
            v25 = 480;
            v26 = 245;
            sub_192cd("YEAR_SELECTBAR.GPZP", g_16a670, &v22, 1);
            v30 = 504;
            iter = 229;
            sub_191b5(g_16a670, 0x1283ac, &v27, 1);
            iter += 48;
            sub_191b5(g_16a670, 0x127dac, &v27, 1);
            node = 490;
            v40 = 251;
            v15 = *&v43[4];
            v43 = (char[6])&v15;
            v16 = *&v43[5];
            v17 = v45;
            v18 = v46;
            sub_15565(g_16a670, &v37, 2, &v15);
            return (unsigned int)sub_19b59();
        }
        wcsncpy(&v22, L"  ", 2);
        if (a0 != 1)
        {
            if (a0 != 2)
                goto LABEL_1abbf;
            v5 = v53;
            v40 = 71;
            v13 = v54;
            node = 0xee;
            v72 = 229;
            v73 = 625;
            v74 = 245;
            v75 = 617;
        }
        else
        {
            v6 = v49;
            v40 = 71;
            v13 = v50;
            node = 183;
            v72 = 229;
            v73 = 570;
            v74 = 245;
            v75 = 562;
        }
    }
    else
    {
        if (a0 == 2)
        {
            wcsncpy(&v22, L"@ ", 2);
            v25 = 590;
            v26 = 245;
            sub_192cd("YEAR_SELECTBAR.GPZP", g_16a670, &v22, 1);
            iter = 229;
            v30 = 614;
            sub_191b5(g_16a670, 0x1283ac, &v27, 1);
            iter += 48;
            sub_191b5(g_16a670, 0x127dac, &v27, 1);
            node = 600;
            v40 = 251;
            v15 = v51;
            v43 = (char[6])&v15;
            v16 = v52;
            v17 = v53;
            v18 = v54;
            sub_15565(g_16a670, &v37, 2, &v15);
            return (unsigned int)sub_19b59();
        }
        wcsncpy(&v22, L"  ", 2);
        if (a0 == 1)
        {
            v12 = v47;
            v40 = 71;
            v13 = v48;
            node = 161;
            v72 = 229;
            v73 = 548;
            v74 = 245;
            v75 = 540;
        }
        else if (a0)
        {
LABEL_1abbf:
            if (a0 == sub_3)
            {
                v10 = *&v55[1];
                v40 = 116;
                v13 = *&v55[2];
                node = (unsigned short)sub_75;
                v72 = 274;
                v73 = 504;
                v74 = 290;
                v75 = 496;
            }
            else if (a0 == 4)
            {
                v9 = v56;
                v40 = 116;
                v13 = v57;
                node = 172;
                v72 = 274;
                v73 = 559;
                v74 = 290;
                v75 = 551;
            }
            else if (a0 == 5)
            {
                v8 = v58;
                v40 = 116;
                v13 = *&v59[0];
                node = 227;
                v72 = 274;
                v73 = 614;
                v74 = 290;
                v75 = 606;
            }
            else if (a0 != 6)
            {
                v75 = 384;
                v74 = 180;
                v73 = 392;
                v72 = 164;
            }
            else
            {
                v7 = v2;
                v40 = 161;
                v13 = *(char *)((void*)&v2 + 1);
                node = 139;
                v72 = 319;
                v73 = 526;
                v74 = 335;
                v75 = 518;
            }
        }
        else
        {
            v11 = *&v43[4];
            v40 = 71;
            v13 = *&v43[5];
            node = 106;
            v72 = 229;
            v73 = 493;
            v74 = 245;
            v75 = 485;
        }
    }
    v25 = v75;
    v26 = v74;
    sub_192cd("DAY_SELECTBAR.GPZP", g_16a670, &v22, 1);
    v30 = v73;
    iter = v72;
    sub_191b5(g_16a670, 0x1283ac, &v27, 1);
    iter += 48;
    sub_191b5(g_16a670, 0x127dac, &v27, 1);
    v40 += 180;
    node += 384;
    v43 = (char[6])&v4;
    sub_15565(g_16a670, &v37, 2, v40);
    return (unsigned int)sub_19b59();
}
