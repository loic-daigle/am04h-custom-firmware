typedef struct st_19a7d_0 {
    char padding_0[36];
    struct st_19a7d_1 *field_24;
} st_19a7d_0;

typedef struct st_19a7d_1 {
    unsigned int field_0;
} st_19a7d_1;


void sub_19a7d(int a0, int a1, char *a2, int a3)
{
    int v12;  // r0
    unsigned short v13;  // r0
    unsigned int v14;  // r3
    st_19a7d_0 *v15;  // r5
    unsigned int v0;  // [bp-0x40]
    int v1;  // [bp-0x38], Other Possible Types: unsigned int
    int v2;  // [bp-0x34], Other Possible Types: unsigned short
    unsigned short v3;  // [bp-0x28]
    int v4;  // [bp-0x20]
    int v5;  // [bp-0x1c]
    int v6;  // [bp-0x18]
    int v7;  // [bp-0x14]
    int v8;  // [bp-0x10]
    int v9;  // [bp-0xc]
    int v10;  // [bp-0x8]
    int v11;  // [bp-0x4]

    v12 = 15728960;
    v0 = 15728960;
    v1 = 11796864;
    v2 = 0;
    if (!*(char *)0x16a677)
    {
        *(unsigned short *)((char *)&v1 + 2) = (unsigned short)(*a2 & sub_3) * 40 + 230;
        v0 = CONCAT(40, 296);
        *(unsigned short *)&v1 = 397;
        v12 = sub_192cd("SELECTBAR_LONG.GPZP", *0x16a670, &v0, 1, v0);
    }
    v13 = sub_1248d(v12, 0, 0x400, 600, v0, 0x8c71, v1, 0, 0, CONCAT(600, 0x400), 0, 0, v4, v5, v6, v7, v8, v9, v10, v11);
    v2 = 0xffff;
    if (a0 != 262)
        v14 = (a0 != 262 ? a0 & 15 : 0xffff);
    else
        v14 = 6;
    v15 = 1484388 + v14 * 4;
    v3 = v13 - 1;
    v15->field_24();
    sub_197c5(a0, a1, &v2, 1);
    sub_19031(a2, a3);
    sub_19945(a0, &v2, a2);
    return;
}
