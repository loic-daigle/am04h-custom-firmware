typedef struct st_191b5_0 {
    unsigned short field_0;
    unsigned short field_2;
    unsigned int field_4;
    unsigned short field_8;
    unsigned short field_a;
} st_191b5_0;


int sub_192cd(unsigned int a0, unsigned int a1, st_191b5_0 *a2, unsigned int a3)
{
    unsigned int v0;  // r4
    int v1;  // r9
    unsigned int v2;  // r8
    unsigned int v3;  // r0
    unsigned int v4;  // r10
    unsigned int v5;  // r0

    v0 = sub_457bd() & 0xffff;
    if (v0 == 0xffff)
        return 0xffffffff;
    v1 = sub_45849(v0);
    v2 = sub_454fd(v1);
    if (!v2)
    {
        sub_266dd("allocate BACKGROUND.GPZP read buffer fail.[%d]\r\n", v1);
        return 0xffffffff;
    }
    v3 = sub_45ac5(v0, v2, v1);
    if (v3)
    {
        sub_266dd("Failed to read icon_buffer resource\r\n");
        sub_45659(v2);
        return 0xffffffff;
    }
    v4 = sub_454fd(a2->field_2 * a2->field_0 * 2);
    if (!v4)
    {
        sub_45659(v2);
        sub_45659(v4);
        sub_266dd("setting allocate icon_buffer buffer fail.[%d]\r\n", v1);
        return 0xffffffff;
    }
    v5 = sub_5015d(v2 + 4, v4);
    if (v5 == 0xffffffff)
    {
        sub_266dd("Failed to unzip GPZP file\r\n");
        sub_45659(v2);
        sub_45659(v4);
        return v5;
    }
    sub_45659(v2);
    sub_191b5(a1, v4, a2, a3);
    sub_45659(v4);
    return v3;
}
