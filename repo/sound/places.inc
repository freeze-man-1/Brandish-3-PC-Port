// where the driver's services begin, and the sum of their first 8 bytes
const Place places[] = {
    {Kind::Beeper, Play, 0x18ED, 0xDD1D6522},
    {Kind::Beeper, Stop, 0x194F, 0x6E4FB564},
    {Kind::Opn, Play, 0x1970, 0xDD1D6522},
    {Kind::Opn, Stop, 0x19F6, 0xDC8F9AC4},
    {Kind::Opna, Play, 0x197D, 0xDD1D6522},
    {Kind::Opna, Stop, 0x1A31, 0xDC8F9AC4},
    {Kind::Beeper, Begin, 0x188A, 0xB4AED460},
    {Kind::Beeper, Remove, 0x18CD, 0x29786038},
    {Kind::Opn, Begin, 0x188A, 0xA4DFF458},
    {Kind::Opn, Remove, 0x1923, 0xDAB733AF},
    {Kind::Opna, Begin, 0x188A, 0x1442B660},
    {Kind::Opna, Remove, 0x1927, 0xA114A056},
};
