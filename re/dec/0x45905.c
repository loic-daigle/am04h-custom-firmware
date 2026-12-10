typedef struct st_45905_0 {
    char padding_0[20];
    unsigned int field_14;
    char padding_18[4];
    unsigned short field_1c;
} st_45905_0;


unsigned int sub_45905(unsigned int a0, unsigned int a1, unsigned int a2)
{
    st_45905_0 *v0;  // r0
    unsigned int v1;  // r5
    unsigned int v2;  // r3
    unsigned int v3;  // r3
    unsigned int i;  // r4
    unsigned int v5;  // r1
    unsigned int v6;  // r4

    v0 = *(int *)0x1769ec + a0 * 32;
    v1 = v0->field_1c - a1;
    v3 = (v1 <= v2 ? v1 : v2);
    if (!(v3 * 2))
        return 0;
    i = 0;
    v5 = 0;
    do
    {
        v6 = i + 1 & 0xffff;
        sub_458c9((*(int *)0x194a9c + v0->field_14 + 0xa00 + a1) * 0x200 + v5 * 0x100, v5 * 0x100 + a2);
        i = v6;
        v5 = v6;
    } while ((int)i < (int)(v3 * 2));
    return 0;
}
