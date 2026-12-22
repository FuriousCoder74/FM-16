#include "fm16.h"

struct MachineInfo {
    fm_word id;
    MachineInfo() : id(fm_read(0)) {}
};
MachineInfo machine;

template<unsigned Factor> class Scale {
    fm_word bias;
public:
    explicit Scale(fm_word add) : bias(add) {}
    __attribute__((noinline)) fm_word apply(fm_word x) const {
        return x * Factor + bias;
    }
};
void fm_worker() {
    const Scale<7> scale(fm_core());
    fm_send(scale.apply(fm_recv()));
}
int fm_main() {
    fm_puts("C++ ON GEMINI-16\n");
    if (machine.id != 0x4616) return 4;
    fm_start_worker();
    fm_send(6);
    return fm_recv() == 43 ? 0x600d : 3;
}
