extern unsigned int g_16a66c;
extern unsigned int g_16a670;
extern char g_16a674;
extern char g_16a675;
extern char g_16a676;
extern char g_16a677;

int sub_18e99(unsigned int a0)
{
    unsigned int v0;  // r0

    sub_8c89(0x61000000, 0);
    while (1)
    {
        v0 = sub_8ce5();
        if (!v0)
            break;
        sub_48291(30);
    }
    if (g_16a66c)
    {
        sub_6cf9(1482220);
        g_16a66c = v0;
        if (g_16a670)
        {
LABEL_18ef5:
            sub_6cf9(1482220);
            g_16a670 = 0;
        }
    }
    else if (g_16a670)
    {
        goto LABEL_18ef5;
    }
    g_16a674 = 0;
    g_16a675 = 0;
    g_16a676 = 0;
    g_16a677 = 2;
    if (a0 != 258)
        sub_18e75();
    else
        sub_18e75(sub_2e19(1623792));
    return sub_266dd("setting exit\r\n");
}
