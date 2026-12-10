extern int g_169d4c;
extern unsigned int g_18e8f4;

int sub_81bd(int a0, int a1)
{
    int v1;  // r4
    int *v2;  // r3
    int *v3;  // r3
    int v4;  // r6
    int v5;  // r0
    int v8;  // r7
    int v9;  // r3
    int v10;  // r0
    int v0;  // [bp-0x28]

    v1 = a0;
    if (!a0)
        return a0;
    if (a1 != 6)
    {
        v2 = 0x169dd8;
        while (1)
        {
            v3 = v2 + 1;
            if (*v2 == v1)
                break;
            v2 = v3;
            if (v2 == 0x169dec)
            {
                v4 = sub_6c91(1482220);
                if (v4)
                {
                    v0 = 0;
                    sub_2b349(v1, v4);
                    v1 = v4;
                    break;
                }
                else
                {
                    switch (a1)
                    {
                    case 3:
                        v5 = 0x4000000;
                        break;
                    case 4:
                        v5 = 0x5000000;
                        break;
                    case 1:
                        sub_8c89();
                        return sub_266dd(0x8395c);
                    default:
                        return v4;
                    }
                    return sub_8c89(v5, v1);
                }
            }
        }
        if (a1 != 4)
        {
            if (a1 != 5)
            {
LABEL_821d:
                if (!*(char *)0x169d70 && !*(char *)0x169d71 && !*(char *)0x169d72 || (sub_60f5(v1), *(char *)0x169d70 != 1))
                {
                    sub_72f1();
                    if (*(char *)0x169e58 != 1)
                        g_169d4c = 0;
                    else
                        sub_5af9(a1 & 0xff);
                    if (*0x169dd4)
                    {
                        if (*(short *)0x1941c0 == 259)
                            goto LABEL_82c7;
                        v9 = 0;
                    }
                    else if (!*0x169e60)
                    {
                        if (!g_169d4c)
                            goto LABEL_82c7;
                        v9 = 1;
                    }
                    else
                    {
                        v9 = 1;
                    }
                    sub_73d5(v1, 1482068, 477, 15, v9);
LABEL_82c7:
                    if (*0x169e64)
                    {
                        if (*(char *)0x16a358 == 1)
                            sub_5aa5(v1);
                        sub_7e39(v1);
                    }
                    if (*0x169dca == 0xff)
                    {
                        sub_5d9d(v1);
                        sub_5fed(v1);
                    }
                }
            }
            else
            {
                sub_8091(v1, sub_11a25() & 0xff);
            }
        }
        v10 = sub_6cf9();
        g_18e8f4 = 1;
        return v10;
    }
    v8 = sub_6c91(1482220);
    if (!v8)
        return sub_6cf9(1482260, v1);
    sub_5bfd(v1, ((unsigned int)(*(int *)0x16e5ac) >> 5) * 16, (unsigned int)(*(int *)0x16e5b0) >> 1, v8);
    sub_6cf9();
    v1 = v8;
    goto LABEL_821d;
}
