typedef struct st_454fd_1 {
    struct st_454fd_1 *field_0;
    char field_3;
    struct st_454fd_0 *field_4;
} st_454fd_1;

typedef struct st_454fd_0 {
    char padding_0[4];
    struct st_454fd_1 *field_4;
    struct st_454fd_0 *field_8;
} st_454fd_0;

extern unsigned int g_1769e4;
extern unsigned int g_1769e8;

st_454fd_1 * sub_454fd(st_454fd_1 *a0)
{
    st_454fd_1 *v0;  // r5
    unsigned int v1;  // r8
    st_454fd_1 *v2;  // r4
    st_454fd_0 *v5;  // r2
    int v6;  // r0
    st_454fd_1 *v7;  // r2
    int v8;  // r1

    v0 = *(int *)0x1769b8;
    if (!a0)
        return a0;
    v1 = a0 + sub_3 >> 2;
    sub_47fa5();
    do
    {
        v2 = v0->field_0;
        if (!v2)
        {
            sub_480e9(sub_453ed(sub_266dd("MM fail in gp_malloc(size=%d)\r\n", v1 * 4), v1 * 4));
            return 0;
        }
        if (v1 + 2 < (char *)v2 - *(int *)&v0->field_3 >> 2)
        {
            v5 = *(int *)&v0->field_3;
            v6 = g_1769e4;
            v7 = &v5->field_4;
            v5->field_4 = v2;
            v8 = g_1769e8;
            v0->field_0 = v7;
            v5->field_8 = &(&v7->field_3)[4 * v1];
            g_1769e4 = v6 + 1;
            g_1769e8 = g_1769e4;
            sub_480e9(v6, v8, g_1769e4, 1534384);
            return &v0->field_0->field_4;
        }
        if (v2 < (unsigned int)*(int *)0x1769b0)
            break;
        v0 = v2;
    } while ((unsigned int)*(int *)0x1769b4 >= v0);
    sub_453ed(sub_266dd("MM Error 2\r\n"));
    while (1)
    ;
}
