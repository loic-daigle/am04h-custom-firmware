typedef struct st_14eb1_0 {
    char padding_0[12];
    unsigned short field_c;
} st_14eb1_0;

typedef struct st_14eb1_1 {
    char padding_0[4];
    struct st_14eb1_0 *field_4;
} st_14eb1_1;

extern st_14eb1_0 *g_16a5a8;
extern unsigned short g_16a5ac;
extern unsigned int g_1941c4;
extern st_14eb1_1 *g_1941c8;
extern unsigned short g_1941cc;
extern unsigned short g_1941ce;
extern unsigned int g_1941d0;
extern int g_1941d4;
extern unsigned int g_1941d8;
extern int g_1941dc;
extern unsigned short g_1941e0;
extern unsigned short g_1941e2;

st_14eb1_0 * sub_14eb1(void)
{
    st_14eb1_0 *v0;  // r6
    st_14eb1_0 *v1;  // r4
    unsigned int v2;  // r2
    unsigned int v3;  // r3
    int v4;  // r0

    if (g_16a5a8)
        sub_1497d();
    g_16a5a8 = sub_454fd(320);
    if (!g_16a5a8)
    {
        sub_266dd("Failed to allocate resource_header in umi_resource_init\r\n");
        return 0xffffffff;
    }
    g_16a5ac = sub_457bd("GPRS.PAK");
    if (g_16a5ac != 0xffff)
    {
        v0 = sub_14a2d(0, g_16a5a8, 320);
        if (!v0)
        {
            g_16a5a8->field_c = 19;
            v1 = sub_454fd(800);
            if (!v1)
            {
                sub_266dd("Failed to allocate buffer_ptr in umi_resource_init\r\n");
                sub_45659(g_16a5a8);
                g_16a5a8 = v0;
                return 0xffffffff;
            }
            sub_4628d();
            sub_45659(g_16a5a8);
            g_16a5a8 = v1;
            g_1941c8 = &v1[22].field_c;
            g_1941d4 = &v1[29].padding_0[10];
            g_1941dc = &v1[36].padding_0[8];
            g_1941d0 = &v1[43].padding_0[6];
            if ((int)sub_14c21(g_1941c8, g_1941d4, g_1941dc, 1655248) >= 0)
            {
                v2 = g_1941dc + 96;
            }
            else
            {
                if (g_1941c8->field_4)
                    sub_45659(g_1941c8->field_4);
                g_1941dc = 0;
                g_1941d4 = 0;
                g_1941c8 = 0;
                v2 = 96;
            }
            v3 = g_16a5a8->field_c;
            g_1941d8 = v2;
            g_1941c4 = (v3 + sub_3 & 0xfffffffc) + v2;
            g_1941cc = 65;
            g_1941e2 = 65;
            g_1941ce = 0xffc0;
            g_1941e0 = 0xff80;
            return v0;
        }
        v4 = "Failed to read resource_header in umi_resource_init\r\n";
    }
    else
    {
        v4 = "Failed to open resource from NVRAM \r\n";
    }
    sub_266dd(v4);
    sub_45659(g_16a5a8);
    g_16a5a8 = 0;
    return 0xffffffff;
}
