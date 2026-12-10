typedef struct st_154e1_1 {
    char padding_0[12];
    struct st_154e1_0 *field_c;
    unsigned short field_e;
} st_154e1_1;

typedef struct st_154e1_0 {
    struct st_154e1_0 *field_0;
} st_154e1_0;


st_154e1_0 ** sub_154e1(unsigned int a0, st_154e1_1 *a1, unsigned int a2)
{
    st_154e1_0 **v2;  // r6
    st_154e1_0 **v3;  // r4
    st_154e1_0 **v0;  // [bp-0x28]

    v2 = sub_14a59((short)a1->field_c, *(short *)((char *)&a1->field_c + 2));
    if (!v2)
    {
        sub_266dd("Failed load string\r\n");
        return 0xffffffff;
    }
    v3 = 0;
    while (1)
    {
        if (!(short)a1->field_c)
        {
            if (!*(char *)(v3 + v2))
                break;
        }
        else
        {
            if (!*(short *)((char *)v2 + 0x2 * v3))
                break;
        }
        v0 = 0;
        v3 = (char *)v3 + 1;
        if (sub_15135())
        {
            sub_45659(v2);
            sub_266dd("Failed to draw char font\r\n");
            return 0xffffffff;
        }
    }
    sub_45659(v2);
    return 0;
}
