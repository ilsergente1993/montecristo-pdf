#ifndef PDFVIEWER_OBFUSCATED_STRING_H
#define PDFVIEWER_OBFUSCATED_STRING_H

#include <cstddef>

namespace obfstr {

constexpr char kBuildKey = static_cast<char>((__TIME__[7] - '0') + (__TIME__[6] - '0') * 10 +
                                             (__TIME__[4] - '0') * 60 + (__TIME__[3] - '0') * 600 +
                                             0x5A);

template <std::size_t Length, char Key = kBuildKey>
class Hidden {
public:
    constexpr Hidden(const char (&text)[Length]) : bytes_{} {
        for (std::size_t i = 0; i < Length; ++i) bytes_[i] = static_cast<char>(text[i] ^ Key);
    }

    const char *reveal() {
        if (!revealed_) {
            for (std::size_t i = 0; i < Length; ++i) bytes_[i] = static_cast<char>(bytes_[i] ^ Key);
            revealed_ = true;
        }
        return bytes_;
    }

private:
    char bytes_[Length];
    bool revealed_ = false;
};

}

#define OBFUSCATED_STRING(text) \
    ([]() -> const char * { \
        static obfstr::Hidden<sizeof(text)> hidden(text); \
        return hidden.reveal(); \
    }())

#endif
