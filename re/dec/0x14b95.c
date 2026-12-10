typedef struct st_14b95_0 {
    char padding_0[12];
    void* field_c;
    unsigned short field_e;
} st_14b95_0;

typedef struct st_14b95_1 {
    void* field_0;
    void* field_2;
} st_14b95_1;


void* sub_14b95(st_14b95_0 *a0, st_14b95_1 *a1)
{
    void* v0;  // r0
    void* v1;  // r8
    void* v2;  // r4
    void* v3;  // r0
    void* v4;  // r0
    void* v5;  // r3

    v0 = sub_14a59((short)a0->field_c, *(short *)((char *)&a0->field_c + 2));
    v1 = v0;
    if (!v0)
    {
        sub_266dd("Failed load string\r\n");
        return 0xffffffff;
    }
    *(unsigned short *)&a1->field_0 = 0;
    *(unsigned short *)((char *)&a1->field_0 + 2) = 0;
    v2 = v0;
    while (1)
    {
        if (!(short)a0->field_c)
        {
            v3 = *(char *)v2;
            if (!v3)
                break;
            v4 = (95 < v3 - 32 ? 95 : v3);
        }
        else
        {
            v4 = *(short *)((char *)-v0 + 0x2 * v2);
            if (!v4)
                break;
        }
        v2 += 1;
        if (sub_14ae5(v4, a0, a1))
        {
            sub_45659(v1);
            sub_266dd("Failed to draw char font\r\n");
            return 0xffffffff;
        }
    }
    sub_45659(v1);
    v5 = (void*)*(short *)((char *)&a1->field_0 + 2);
    *(short *)&a1->field_0 = (short)a1->field_0 + 2;
    *(unsigned short *)((char *)&a1->field_0 + 2) = (unsigned short)(v5 + 2);
    return 0;
}
