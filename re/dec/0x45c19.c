extern unsigned int g_194a9c;
extern unsigned int g_194ca0;

unsigned int sub_45c19(unsigned int a0, int a1, unsigned int a2)
{
    unsigned int v0;  // r3
    unsigned int v1;  // r7
    unsigned int v2;  // r7
    int v3;  // r6
    unsigned int v4;  // r4
    unsigned int v5;  // r5
    unsigned int i;  // r4
    int v7;  // r6
    unsigned int v8;  // r0

    v0 = g_194ca0 + g_194a9c;
    v1 = v0 & 0xffffff80;
    v2 = (v0 * 0x2000000 ? v1 + 128 : v1) + a0 * 128;
    v3 = a1;
    v4 = (v2 + 0xa00) * 0x200;
    v5 = 0;
    while (1)
    {
        sub_458c9(v4, 1657504);
        v4 += 0x200;
        if (*(int *)0x194aa0 == 0xffffffff && *(int *)0x194aa4 == 0xffffffff)
            break;
        v5 += 1;
        if (v5 == 128)
            return 1;
    }
    if (!v5)
    {
        return 0;
    }
    else if (!a0)
    {
        v8 = v2 + 0x9ff + v5;
        sub_458c9(v8 * 0x200, v3);
        sub_458c9((v8 * 2 + 1) * 0x100, v3 + 0x100);
        return 0;
    }
    else if (a2)
    {
        i = 0;
        v7 = v3;
        do
        {
            i += 1;
            sub_458c9(v7 + (v5 + v2 + 0x9ff) * 0x200 - v3, v7);
            v7 += 0x100;
        } while (a2 * 2 != i);
        return 0;
    }
    else
    {
        return 0;
    }
}
