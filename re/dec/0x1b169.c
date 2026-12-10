typedef struct st_1b169_0 {
    char field_0;
    char padding_1[11];
    unsigned short field_c;
    unsigned short field_e;
} st_1b169_0;

extern unsigned int g_16a666;
extern unsigned int g_16a667;
extern unsigned int g_16a668;
extern int g_16a670;
extern char g_16a675;
extern char g_16a676;
extern char g_16a67c;
extern char g_16a67d;
extern char g_16a67e;
extern char g_16a67f;
extern char g_16a680;
extern char g_16a681;
extern unsigned int g_16a682;
extern char g_16a683;
extern char g_16a684;
extern unsigned int g_16a685;
extern unsigned int g_194234;

unsigned int sub_1b169(st_1b169_0 *a0, unsigned int a1, char *a2)
{
    unsigned int v7;  // r5
    unsigned int v8;  // r4
    int v17;  // r1
    unsigned int v9;  // r3
    unsigned int v10;  // r4
    char v11;  // r3
    char v12;  // r0
    unsigned int v13;  // r3
    unsigned int v15;  // r3
    int v16;  // r0
    unsigned int v0;  // [bp-0x40]
    char v1;  // [bp-0x2c], Other Possible Types: unsigned int
    unsigned int v2;  // [bp-0x28]
    unsigned int v3;  // [bp-0x24]
    unsigned int v4;  // [bp-0x20]
    unsigned int v5;  // [bp-0x1c]
    unsigned int v6;  // [bp-0x18]

    switch (a0->field_e)
    {
    case 5:
        v7 = sub_11b11();
        if (!a1)
        {
            a0->field_e = (unsigned short)v7 + 9;
            sub_154e1(g_16a670, a0, 2);
            return v7;
        }
        else if (a1 == 1)
        {
            *(char *)&g_16a667 = 2;
            *(char *)&g_16a666 = 9;
            sub_1a209(v7, 1);
            return v7;
        }
        else if (a1 == 2)
        {
            sub_11aed(a0->field_0);
            sub_119f9();
            return v7;
        }
    case 6:
        v7 = sub_11a69();
        switch (a1)
        {
        case 0:
            goto LABEL_1b5bd;
        case 1:
            *(char *)&g_16a667 = 13;
            *(char *)&g_16a666 = 20;
            sub_1a209(v7, 1);
            return v7;
        case 3:
            goto LABEL_1b281;
        default:
            sub_368f1(*(short *)&a0->field_0);
            sub_11a51(a0->field_0);
            break;
        }
        break;
    case 7:
        v7 = sub_12521();
        if (!a1)
        {
            a0->field_e = (unsigned short)v7 + 33;
            sub_154e1(g_16a670, a0, 2);
            return v7;
        }
        else if (a1 == 1)
        {
            *(char *)&g_16a667 = 2;
            *(char *)&g_16a666 = 33;
            sub_1a209(v7, 1);
            return v7;
        }
        else if (a1 == 2)
        {
            sub_12509(a0->field_0);
            sub_119f9();
            return v7;
        }
    case 8:
        switch (a1)
        {
        case 0:
            sub_154e1(g_16a670, a0, 2);
            return v7;
        case 1:
            sub_11bfd(g_16a683, g_16a684);
            *(char *)&g_16a685 = 0;
            *(char *)&g_16a667 = 6;
            *(char *)&g_16a666 = 39;
            *(unsigned short *)&g_16a668 = 8;
            v7 = g_16a683;
            sub_1a209(g_16a683, 1);
            return g_16a683;
        case 4:
            *(char *)&g_16a685 = 1;
            if (!g_16a683)
            {
LABEL_1b7cb:
                v7 = sub_11bb9(g_16a683);
                *(char *)&g_16a667 = 2;
                *(char *)&g_16a666 = 33;
            }
            else if (g_16a683 == 1)
            {
                v7 = sub_11bb9();
                *(char *)&g_16a667 = (char)sub_3;
                *(char *)&g_16a666 = 45;
            }
            else if (g_16a683 == 2)
            {
                v7 = sub_11bb9();
                *(char *)&g_16a667 = (char)sub_3;
                *(char *)&g_16a666 = 48;
            }
            else if (g_16a683 == sub_3)
            {
                v7 = sub_11bb9();
                *(char *)&g_16a667 = 2;
                *(char *)&g_16a666 = 0x33;
            }
            else if (g_16a683 == 4)
            {
                v7 = sub_11bb9(4);
                *(char *)&g_16a667 = (char)sub_3;
                *(char *)&g_16a666 = 53;
            }
            else if (g_16a683 == 5)
            {
                goto LABEL_1b7cb;
            }
            g_16a684 = v7;
            sub_1a209(v7, 1);
            return v7;
        default:
            break;
        }
    case 56:
        v7 = sub_11e95();
        sub_266dd("STR_RESOLUTION2 curr_tag = %d\r\n", v7);
        if (!a1)
        {
            a0->field_e = (unsigned short)v7 + 66;
            sub_154e1(g_16a670, a0, 2);
            return v7;
        }
        else if (a1 == 1)
        {
            *(char *)&g_16a667 = 9;
            *(char *)&g_16a666 = 66;
            sub_1a209(v7, 1);
            return v7;
        }
        else if (a1 == 2)
        {
            sub_11e69(a0->field_0);
            sub_119f9();
            return v7;
        }
    case 57:
        v7 = sub_11fd1();
        if (!a1)
        {
            a0->field_e = (unsigned short)v7 + 33;
            sub_154e1(g_16a670, a0, 2);
            return v7;
        }
        else if (a1 == 1)
        {
            *(char *)&g_16a667 = 2;
            *(char *)&g_16a666 = 33;
            sub_1a209(v7, 1);
            return v7;
        }
        else if (a1 == 2)
        {
            sub_11fb9(a0->field_0);
            sub_119f9();
            return v7;
        }
    case 58:
        v7 = sub_11ecd();
        if (!a1)
        {
            a0->field_e = (unsigned short)v7 + 75;
            sub_154e1(g_16a670, a0, 2);
            return v7;
        }
        else if (a1 == 1)
        {
            *(char *)&g_16a667 = (char)sub_3;
            *(char *)&g_16a666 = 75;
            sub_1a209(v7, 1);
            return v7;
        }
        else if (a1 == 2)
        {
            sub_11ea1(a0->field_0);
            sub_119f9();
            return v7;
        }
    case 59:
        v7 = sub_11f85();
        switch (a1)
        {
        case 0:
            a0->field_e = (unsigned short)v7 + 78;
            sub_154e1(g_16a670, a0, 2);
            return v7;
        case 1:
            *(char *)&g_16a667 = (char)sub_3;
            *(char *)&g_16a666 = 78;
            sub_1a209(v7, 1);
            return v7;
        case 3:
            goto LABEL_1b281;
        default:
            sub_49bcd(a0->field_0);
            sub_11f6d(a0->field_0);
            break;
        }
        break;
    case 60:
        v7 = sub_11f15();
        switch (a1)
        {
        case 0:
            a0->field_e = (unsigned short)v7 + 86;
            sub_154e1(g_16a670, a0, 2);
            return v7;
        case 1:
            *(char *)&g_16a667 = (char)sub_3;
            *(char *)&g_16a666 = 86;
            sub_1a209(v7, 1);
            return v7;
        case 3:
LABEL_1b281:
            return v7;
        default:
            sub_11efd(a0->field_0);
            break;
        }
        break;
    case 61:
        v7 = sub_11a91();
        switch (a1)
        {
        case 0:
LABEL_1b5bd:
            a0->field_e = (unsigned short)v7 + 20;
            sub_154e1(g_16a670, a0, 2);
            return v7;
        case 1:
            *(char *)&g_16a667 = 13;
            *(char *)&g_16a666 = 20;
            sub_1a209(v7, 1);
            return v7;
        case 3:
            goto LABEL_1b281;
        default:
            sub_368f1(*(short *)&a0->field_0);
            sub_11a75(a0->field_0);
            break;
        }
        break;
    case 62:
        v7 = sub_12549();
        if (!a1)
        {
            a0->field_e = (unsigned short)v7 + 90;
            sub_154e1(g_16a670, a0, 2);
            return v7;
        }
        else if (a1 == 1)
        {
            *(char *)&g_16a667 = (char)sub_3;
            *(char *)&g_16a666 = 90;
            sub_1a209(v7, 1);
            return v7;
        }
        else if (a1 == 2)
        {
            sub_1252d(a0->field_0);
            sub_119f9();
            return v7;
        }
    case 93:
        switch (a1)
        {
        case 0:
            sub_154e1(g_16a670, a0, 2);
            return v7;
        case 1:
            *(char *)&g_16a667 = 2;
            *(char *)&g_16a666 = 95;
            *(unsigned short *)&g_16a668 = 93;
            v7 = 0;
            sub_1a209(0, 1);
            return 0;
        case 4:
            g_16a675 = *(short *)&a0->field_0;
            *(char *)&g_16a667 = 2;
            *(char *)&g_16a666 = 97;
            *(unsigned short *)&g_16a668 = 0;
            v7 = 0;
            sub_1a209(0, 1);
            return 0;
        case 2:
            if (!g_16a675)
            {
                if (*(short *)&a0->field_0 != 1)
                {
                    sub_119f9();
                    return v7;
                }
                v0 = 0;
                *(unsigned short *)&g_16a668 = 43605;
                sub_1d9(*0x1942a8, "hs");
                sub_119f9();
                return v7;
            }
            if (g_16a675 != 1)
            {
                sub_119f9();
                return v7;
            }
            if (*(short *)&a0->field_0 != 1)
            {
                sub_119f9();
                return v7;
            }
            v16 = *0x1942a8;
            v0 = 0;
            v17 = 20509;
            break;
        default:
            break;
        }
        goto LABEL_1b807;
    case 94:
        switch (a1)
        {
        case 0:
            sub_154e1(g_16a670, a0, 2);
            return v7;
        case 1:
            *(char *)&g_16a667 = 4;
            *(char *)&g_16a666 = 99;
            *(unsigned short *)&g_16a668 = 94;
            v7 = 0;
            sub_1a209(0, 1);
            return 0;
        case 4:
            g_16a676 = *(short *)&a0->field_0;
            *(char *)&g_16a667 = 2;
            *(char *)&g_16a666 = 97;
            *(unsigned short *)&g_16a668 = 0;
            sub_1a209(0, 1);
            return 0;
        case 2:
            if (!g_16a676)
            {
                if (*(short *)&a0->field_0 != 1)
                {
                    sub_119f9();
                    return v7;
                }
                *(unsigned short *)&g_16a668 = 43605;
                sub_1d9(*0x1942a8, 0x501e, a0, 4, 0);
                sub_119f9();
                return v7;
            }
            if (g_16a676 != 1)
            {
                if (g_16a676 != 2)
                {
                    if (g_16a676 != sub_3)
                    {
                        sub_119f9();
                        return v7;
                    }
                    if (*(short *)&a0->field_0 != 1)
                    {
                        sub_119f9();
                        return v7;
                    }
                    v16 = *0x1942a8;
                    v0 = 0;
                    v17 = 20513;
                    break;
                }
                else
                {
                    if (*(short *)&a0->field_0 != 1)
                    {
                        sub_119f9();
                        return v7;
                    }
                    v16 = *0x1942a8;
                    v0 = 0;
                    v17 = 20511;
                    break;
                }
            }
            else
            {
                if (*(short *)&a0->field_0 != 1)
                {
                    sub_119f9();
                    return v7;
                }
                *(unsigned short *)&g_16a668 = 43605;
                sub_1d9(*0x1942a8, 0x5020, a0, 4, 0);
                sub_119f9();
                return v7;
            }
        default:
            break;
        }
LABEL_1b807:
        *(unsigned short *)&g_16a668 = 43605;
        sub_1d9(v16, v17, a0, 4, v0);
        sub_48291(50);
        sub_119f9();
        return v7;
    case 107:
        if (!a1)
        {
            sub_154e1(g_16a670, a0, 2);
            return v7;
        }
        else if (a1 == 1)
        {
            *(unsigned short *)&g_16a668 = 92;
            *(char *)&g_16a682 = sub_11ff9(sub_450a1(&v1));
            if (!(char)g_16a682)
            {
                *(char *)&g_16a666 = 0;
                g_16a67c = (char)v6 + 48;
                *(char *)&g_16a667 = 100;
                g_16a67d = v5;
                g_16a67e = v4;
            }
            else
            {
                if ((char)g_16a682 != 1)
                {
                    v11 = v6;
                    if ((char)g_16a682 != 2)
                    {
                        g_16a67d = v5;
                        g_16a67c = v11 + 48;
                        *(char *)&g_16a682 = 0;
                        *(char *)&g_16a666 = 0;
                        *(char *)&g_16a667 = 100;
                        g_16a67e = v4;
                    }
                    else
                    {
                        *(char *)&g_16a666 = 1;
                        g_16a67e = v11 + 48;
                        *(char *)&g_16a667 = 13;
                        g_16a67c = v5;
                        g_16a67d = v4;
                    }
                }
                else
                {
                    *(char *)&g_16a666 = 1;
                    v12 = sub_1a721(g_16a67d, g_16a67c);
                    g_16a67c = v4;
                    *(char *)&g_16a667 = v12 + 1;
                    g_16a67e = (char)v6 + 48;
                    g_16a67d = v5;
                }
            }
            g_16a67f = v3;
            g_16a680 = v2;
            g_16a681 = v1;
            sub_1a98d(0);
            return 0;
        }
        else if (a1 == 2)
        {
            v8 = *a2 + 1;
            *a2 = v8;
            if (v8 == 7)
            {
                *a2 = 0;
                if (!(char)g_16a682)
                {
LABEL_1b2b3:
                    *(char *)&g_16a667 = 100;
                    *(char *)&g_16a666 = 14;
                    v8 = 0;
                }
                else
                {
                    if ((char)g_16a682 == 1)
                        goto LABEL_1b8dd;
                    if ((char)g_16a682 == 2)
                        goto LABEL_1b84f;
LABEL_1b7b9:
                    v8 = *a2;
                }
            }
            else if (!(char)g_16a682)
            {
                if (!v8)
                    goto LABEL_1b2b3;
                if (v8 != 1)
                {
                    if (v8 != 2)
                    {
                        if (v8 != sub_3)
                        {
                            *(char *)&g_16a666 = 0;
                            *(char *)&g_16a667 = (v8 != 6 ? 60 : sub_3);
                        }
                        else
                        {
                            *(char *)&g_16a666 = 0;
                            *(char *)&g_16a667 = 24;
                        }
                    }
                    else
                    {
                        *(char *)&g_16a666 = 1;
                        *(char *)&g_16a667 = (char)sub_1a721(g_16a67d, g_16a67c) + 1;
                    }
                }
                else
                {
                    *(char *)&g_16a666 = 1;
                    *(char *)&g_16a667 = 13;
                }
            }
            else if ((char)g_16a682 != 1)
            {
                if ((char)g_16a682 != 2)
                    goto LABEL_1b7b9;
                if (!v8)
                    goto LABEL_1b84f;
                if (v8 != 1)
                {
LABEL_1b8a5:
                    if (v8 == 2)
                    {
                        v8 = *a2;
                        *(char *)&g_16a667 = 100;
                        *(char *)&g_16a666 = 14;
                    }
                    else if (v8 != sub_3)
                    {
                        v9 = (v8 == 6 ? sub_3 : (char)g_16a682);
                        v10 = *a2;
                        *(char *)&g_16a666 = 0;
                        *(char *)&g_16a667 = (v8 != 6 ? 60 : v9);
                        v8 = v10;
                    }
                    else
                    {
                        v8 = *a2;
                        *(char *)&g_16a666 = 0;
                        *(char *)&g_16a667 = 24;
                    }
                }
                else
                {
LABEL_1b8dd:
                    *(char *)&g_16a666 = 1;
                    *(char *)&g_16a667 = (char)sub_1a721(g_16a67d, g_16a67c) + 1;
                    v8 = *a2;
                }
            }
            else
            {
                if (!v8)
                    goto LABEL_1b8dd;
                if (v8 != 1)
                    goto LABEL_1b8a5;
LABEL_1b84f:
                v8 = *a2;
                *(char *)&g_16a666 = 1;
                *(char *)&g_16a667 = 13;
            }
            sub_1a98d(v8);
            sub_119f9();
            return v7;
        }
    case 108:
        v7 = sub_12331();
        if (!a1)
        {
            a0->field_e = (unsigned short)v7 + 0x77;
            sub_154e1(g_16a670, a0, 2);
            return v7;
        }
        else if (a1 == 1)
        {
            *(char *)&g_16a667 = 4;
            *(char *)&g_16a666 = 0x77;
            sub_1a209(v7, 1);
            return v7;
        }
        else if (a1 == 2)
        {
            sub_12319(a0->field_0);
            sub_119f9();
            return v7;
        }
    case 109:
        v7 = sub_12359();
        if (!a1)
        {
            a0->field_e = (unsigned short)v7 + 0x77;
            sub_154e1(g_16a670, a0, 2);
            return v7;
        }
        else if (a1 == 1)
        {
            *(char *)&g_16a667 = 4;
            *(char *)&g_16a666 = 0x77;
            sub_1a209(v7, 1);
            return v7;
        }
        else if (a1 == 2)
        {
            sub_1233d(a0->field_0);
            sub_119f9();
            return v7;
        }
    case 110:
        v7 = (sub_1248d() & 0xff) - 1 & 0xff;
        if (!a1)
        {
            a0->field_e = 0;
            a0->field_c = v7;
            sub_154e1(g_16a670, a0, 2);
            return v7;
        }
        else if (a1 == 1)
        {
            *(char *)&g_16a667 = (sub_14a1d() & 0xff) - 4;
            *(char *)&g_16a666 = 0;
            sub_1a209(v7, 1);
            return v7;
        }
        else if (a1 == 2)
        {
            sub_12471(a0->field_0);
            sub_119f9();
            return v7;
        }
    case 111:
        v7 = sub_12419();
        if (!a1)
        {
            a0->field_e = (unsigned short)v7 + 129;
            sub_154e1(g_16a670, a0, 2);
            return v7;
        }
        else if (a1 == 1)
        {
            *(char *)&g_16a667 = 2;
            *(char *)&g_16a666 = 129;
            sub_1a209(v7, 1);
            return v7;
        }
        else if (a1 == 2)
        {
            sub_123fd(a0->field_0);
            sub_3d451(*(short *)&a0->field_0);
            sub_119f9();
            return v7;
        }
    case 112:
        v7 = sub_123cd();
        if (!a1)
        {
            a0->field_e = (unsigned short)v7 + 33;
            sub_154e1(g_16a670, a0, 2);
            return v7;
        }
        else if (a1 == 1)
        {
            *(char *)&g_16a667 = 2;
            *(char *)&g_16a666 = 33;
            sub_1a209(v7, 1);
            return v7;
        }
        else if (a1 == 2)
        {
            sub_123b1(a0->field_0);
            sub_119f9();
            return v7;
        }
    case 113:
        if (!a1)
        {
            sub_154e1(g_16a670, a0, 2);
            return v7;
        }
        else if (a1 == 1)
        {
            *(char *)&g_16a667 = 2;
            *(char *)&g_16a666 = 97;
            *(unsigned short *)&g_16a668 = 113;
            v7 = 0;
            sub_1a209(0, 1);
            return 0;
        }
        else if (a1 == 2)
        {
            v15 = *(short *)&a0->field_0;
            *(unsigned short *)&g_16a668 = 0;
            if (v15 != 1)
            {
                sub_119f9();
                return v7;
            }
            else if (sub_1360d() != 0xff)
            {
                *(char *)&g_194234 = 0;
                *(unsigned short *)&g_16a668 = 21930;
                return 0;
            }
            else
            {
                sub_1a4a1();
                return 0;
            }
        }
    case 114:
        if (!a1)
        {
            sub_154e1(g_16a670, a0, 2);
            return v7;
        }
        else if (a1 == 1)
        {
            *(char *)&g_16a667 = 2;
            *(char *)&g_16a666 = 97;
            *(unsigned short *)&g_16a668 = 114;
            v7 = 0;
            sub_1a209(0, 1);
            return 0;
        }
        else if (a1 == 2)
        {
            v13 = *(short *)&a0->field_0;
            *(unsigned short *)&g_16a668 = 0;
            if (v13 == 1)
            {
                sub_10fed(sub_124b1(sub_11d49()));
                sub_119f9();
                return v7;
            }
            sub_119f9();
            return v7;
        }
    case 115:
        if (!a1)
        {
            sub_154e1(g_16a670, a0, 2);
            return 0;
        }
        else if (a1 == 1)
        {
            *(unsigned short *)&g_16a668 = 115;
            sub_1b089();
            return 0;
        }
        else if (a1 != 2)
        {
            v7 = 0;
            break;
        }
        else
        {
            return 0;
        }
    default:
        if (!a1)
        {
            sub_154e1(g_16a670, a0, 2);
            return v7;
        }
    }
    switch (a1)
    {
    case 1: case 4:
        sub_1a209(v7, 1);
        return v7;
    case 2:
        sub_119f9();
        return v7;
    default:
        goto LABEL_1b281;
    }
}
