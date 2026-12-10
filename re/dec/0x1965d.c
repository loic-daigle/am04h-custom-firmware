typedef struct st_1965d_0 {
    struct st_1965d_0 *field_0;
} st_1965d_0;

extern char g_16a665;

void sub_1965d(st_1965d_0 **a0, st_1965d_0 **a1, unsigned int a2, unsigned int a3)
{
    st_1965d_0 **v1;  // r4
    unsigned int v2;  // r5
    st_1965d_0 **v3;  // r12
    st_1965d_0 **v4;  // r7
    unsigned int v5;  // r4
    int v6;  // r4
    int v7;  // r4
    st_1965d_0 **v8;  // r5
    st_1965d_0 **i;  // r2
    st_1965d_0 **v10;  // r2
    unsigned int v0;  // [bp+0x0]

    if (*(short *)0x16a668 == 21930)
        return;
    v1 = *(char *)a1;
    if (v1 == 0xff)
    {
        lr = g_16a665;
        v1 = *(char *)a0;
        v2 = 28674;
        v3 = 0;
        v4 = a0;
    }
    else if (*(short *)0x16a668 != 92)
    {
        lr = *0x16a667;
        v2 = 28674;
        v3 = 0;
        v4 = a1;
    }
    else
    {
        v4 = v1 + 371103;
        lr = *0x16a667;
        v1 = (char)v1[371103];
        v3 = *0x16a666;
        v2 = 28676;
    }
    if (a2 != v2)
    {
        *(char *)v4 = (v3 == v1 ? lr : v1) - 1;
    }
    else
    {
        v5 = (char)v1 + 1;
        *(char *)v4 = (char)((unsigned int)lr <= v5 ? v3 : v5);
    }
    if (*(char *)a1 != 0xff)
        return;
    v6 = 50;
    do
    {
        v7 = v6;
        v8 = sub_6c91(1482220);
        if (v8)
            break;
        sub_48291(1);
        v6 = v7 - 1;
    } while (v7 != 1);
    i = (char *)v8 - 2;
    do
    {
        v10 = (char *)i + 2;
        *(unsigned short *)((char *)i + 2) = 0;
        i = v10;
    } while (i != v8 + "q");
    sub_1945d(a3, v0, a0, v8);
    return;
}
