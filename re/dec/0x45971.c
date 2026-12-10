
int sub_45971(unsigned int a0, unsigned int a1, unsigned int a2, unsigned int a3)
{
    unsigned int v0;  // r0

    v0 = sub_45761();
    if (v0 == 0xffff)
    {
        return 1;
    }
    else if (v0 > *(short *)0x194ca4)
    {
        return 1;
    }
    else
    {
        return sub_45905();
    }
}
