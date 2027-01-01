// ymfm as one piece; the FM registers are used by chip.cpp directly, so all of their functions are wanted
#include "ymfm_opn.cpp"
#include "ymfm_ssg.cpp"
#include "ymfm_adpcm.cpp"
template class ymfm::opn_registers_base<true>;
