typedef struct st_19b8d_0 {
    char padding_0[36];
    struct st_19b8d_1 *field_24;
} st_19b8d_0;

typedef struct st_19b8d_1 {
    unsigned int field_0;
} st_19b8d_1;

extern int g_16a670;
extern int g_16a677;

int sub_19b8d(unsigned int a0, unsigned int a1, char *a2)
{
    int v4;  // r0
    unsigned short v5;  // r0
    unsigned short v6[6];  // r3
    st_19b8d_0 *v7;  // r4
    unsigned int v0;  // [bp-0x40]
    int v1;  // [bp-0x38], Other Possible Types: unsigned int
    unsigned short v2[6];  // [bp-0x34], Other Possible Types: int
    unsigned short v3;  // [bp-0x28]

    v4 = 15728960;
    v0 = 15728960;
    v1 = 11796864;
    v2 = 0;
    if (!(char)g_16a677)
    {
        *(unsigned short *)((char *)&v1 + 2) = (unsigned short)(*a2 & sub_3) * 40 + 230;
        v0 = CONCAT(40, 296);
        *(unsigned short *)&v1 = 397;
        v4 = sub_192cd("SELECTBAR_LONG.GPZP", g_16a670, &v0, 1, v0);
    }
    v5 = sub_1248d(v4, 0, 0x400, 600, v0, 0x8c71, v1, 0, 0, CONCAT(600, 0x400), 0, 0);
    v2 = (unsigned short (16 bits)[6])0xffff;
    if (a0 != 262)
        v6 = (unsigned short (16 bits)[6])(a0 != 262 ? a0 & 15 : 0xffff);
    else
        v6 = (unsigned short (16 bits)[6])6;
    v7 = (st_19b8d_0 *)(1484388 + v6 * 4);
    v3 = v5 - 1;
    v7->field_24();
    sub_197c5(a0, a1, v2, 1);
    sub_19031(a2, 1);
    sub_19945(a0, v2, a2);
    return (unsigned int)sub_19b59();
}
