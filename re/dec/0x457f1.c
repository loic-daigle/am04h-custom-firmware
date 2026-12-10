
unsigned int sub_457f1(unsigned int a0, unsigned int a1, unsigned int a2)
{
    unsigned int *v1;  // r3
    unsigned int *v2;  // r3
    unsigned int v3;  // r4
    unsigned int v4;  // r0
    unsigned int v0;  // [bp-0x4]

    if (!a2)
    {
        v1 = *(int *)0x1769ec + a0 * 32;
        if (a1 >= v1[7] * 0x200)
            return 0xffffffff;
    }
    else if (a2 != 1)
    {
        v1 = *(int *)0x1769ec + a0 * 32;
        a1 = v1[7] * 0x200 - 1;
    }
    else
    {
        v2 = *(int *)0x1769ec + a0 * 32;
        v0 = v3;
        v4 = v2[6] + a1;
        if (v2[7] * 0x200 <= v4)
            return 1;
        v2[6] = v4;
        return v4;
    }
    v1[6] = a1;
    return a1;
}
