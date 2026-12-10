typedef struct st_45659_0 {
    struct st_45659_0 *field_0;
} st_45659_0;

extern st_45659_0 *g_1769e4;

void sub_45659(int a0)
{
    st_45659_0 **v0;  // r4
    st_45659_0 **v1;  // r3
    st_45659_0 **v4;  // r3

    v0 = *(int *)0x1769b8;
    if ((unsigned int)a0 < (unsigned int)*0x1769b0)
        return;
    if ((unsigned int)a0 > (unsigned int)*0x1769b4)
        return;
    sub_47fa5();
    while (1)
    {
        v1 = *v0;
        if (!v1)
        {
            sub_480e9(sub_266dd("ptr=0x%X is not found in gp_free\r\n", a0), a0);
            return;
        }
        if (a0 == v1 + 2)
            break;
        if (v1 < (unsigned int)*(int *)0x1769b0 || !(v0 = v1, (unsigned int)*(int *)0x1769b4 >= v0))
        {
            sub_453ed(sub_266dd("MM Error 4\r\n"));
            while (1)
            ;
        }
    }
    if (g_1769e4)
    {
        g_1769e4 = (char *)g_1769e4 - 1;
    }
    else
    {
        sub_266dd("MM variable is 0\r\n");
        v1 = *v0;
    }
    v4 = *v1;
    if (v4 >= (unsigned int)*(int *)0x1769b0 && v4 <= (unsigned int)*(int *)0x1769b4)
    {
        *v0 = v4;
        sub_480e9();
        return;
    }
    sub_453ed(sub_266dd("MM Error 3\r\n"));
    while (1)
    ;
}
