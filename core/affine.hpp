#pragma once
#include "machine.hpp"

namespace fm {
// Row-major inverse transform. Round ties toward positive infinity.
struct Affine {
    std::int32_t m[6]{};

    template<class Reader> void load(Reader word) {
        for (int i = 0; i < 6; ++i)
            m[i] = std::int32_t(pair(word(2*i), word(2*i+1)));
    }

    void apply(int &x, int &y) const {
        auto sample = [&](int i) {
            return int((std::int64_t(m[i]) * x + std::int64_t(m[i+1]) * y +
                        m[i+2] + 32768) >> 16);
        };
        int u = sample(0);
        y = sample(3);
        x = u;
    }
};

inline int wrap(int x, int size) {
    return (x % size + size) % size;
}
} // namespace fm
