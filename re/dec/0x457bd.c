
unsigned int sub_457bd(unsigned int a0)
{
    unsigned int v0;  // r4

    v0 = sub_45761();
    if (v0 != 0xffff)
        *(unsigned int *)(*(int *)0x1769ec + v0 * 32 + 24) = 0;
    else
        sub_266dd("nv_open retry fail~~~~~~!\r\n");
    return v0;
}
