typedef struct st_45761_0 {
    char field_0;
} st_45761_0;


unsigned int sub_45761(char *a0)
{
    unsigned int v0;  // r6
    char *v1;  // r5
    unsigned int i;  // r7
    unsigned int v3;  // r3
    char *iter;  // r1
    unsigned int v5;  // r3
    unsigned int j;  // r2

    if (!*(short *)0x194ca4)
        return 0xffff;
    v0 = 0;
    v1 = *(int *)0x1769ec - 1;
    i = 0;
    do
    {
        v3 = 0;
        iter = v1;
        do
        {
            v5 = v3;
            if (a0[v5] == 46)
                a0 += 1;
            j = iter[1];
            iter += 1;
            if (!j && sub_3 < v5)
                return i;
            v3 = v5 + 1;
        } while (a0[v5] == j);
        v0 += 1;
        i = v0 & 0xffff;
        v1 += 32;
    } while (i < *(short *)0x194ca4);
    return 0xffff;
}
