/**
 * @file format_utils.hpp
 * @brief Zero-allocation, deterministic fixed-buffer string/number formatter (no stdio/snprintf).
 *
 * Eliminates newlib stdio formatting pull-in (_svfprintf_r, __sf, _impure_data) on STM32F103
 * while guaranteeing NUL-termination and bounds safety on every write.
 */

#ifndef PLANTER_UI_FORMAT_UTILS_HPP_
#define PLANTER_UI_FORMAT_UTILS_HPP_

#include <cstddef>
#include <cstdint>

namespace ui {

/**
 * @brief Lightweight bounds-checked writer into a caller-owned character buffer.
 */
class BufWriter {
public:
    BufWriter(char* buf, size_t capacity) : buf_(buf), cap_(capacity) {
        if ((buf_ != nullptr) && (cap_ > 0u)) {
            buf_[0] = '\0';
        }
    }

    /** @brief Append a single ASCII character if space remains. */
    BufWriter& appendChar(char ch) {
        if ((buf_ == nullptr) || (cap_ <= 1u)) {
            truncated_ = true;
            return *this;
        }
        if (len_ < (cap_ - 1u)) {
            buf_[len_++] = ch;
            buf_[len_] = '\0';
        } else {
            truncated_ = true;
        }
        return *this;
    }

    /** @brief Append a NUL-terminated C string (safely ignores nullptr). */
    BufWriter& appendStr(const char* str) {
        if (str == nullptr) {
            return *this;
        }
        for (size_t i = 0u; str[i] != '\0'; ++i) {
            appendChar(str[i]);
        }
        return *this;
    }

    /**
     * @brief Append an unsigned 32-bit integer in base 10 with optional left padding.
     * @param value     Number to format.
     * @param min_width Minimum field width (0 = natural width).
     * @param pad_char  Left-padding character (e.g. '0' or ' ').
     */
    BufWriter& appendUInt(uint32_t value, uint8_t min_width = 0u, char pad_char = '0') {
        char digits[10];
        size_t count = 0u;
        do {
            digits[count++] = static_cast<char>('0' + (value % 10u));
            value /= 10u;
        } while ((value > 0u) && (count < sizeof(digits)));

        while (count < static_cast<size_t>(min_width)) {
            appendChar(pad_char);
            --min_width;
        }
        while (count > 0u) {
            appendChar(digits[--count]);
        }
        return *this;
    }

    /**
     * @brief Append a signed 32-bit integer in base 10 (handles INT32_MIN without UB).
     */
    BufWriter& appendInt(int32_t value) {
        if (value < 0) {
            appendChar('-');
            const uint32_t mag = 0u - static_cast<uint32_t>(value);
            return appendUInt(mag);
        }
        return appendUInt(static_cast<uint32_t>(value));
    }

    /**
     * @brief Append a fixed-width 8-digit uppercase hexadecimal 32-bit value.
     * @param value  32-bit integer (e.g. stacked PC/LR address).
     * @param prefix Prepend "0x" when true.
     */
    BufWriter& appendHex32(uint32_t value, bool prefix = true) {
        static constexpr char kHex[] = "0123456789ABCDEF";
        if (prefix) {
            appendChar('0');
            appendChar('x');
        }
        for (int shift = 28; shift >= 0; shift -= 4) {
            appendChar(kHex[(value >> static_cast<unsigned>(shift)) & 0xFu]);
        }
        return *this;
    }

    /** @return Number of characters written (excluding NUL terminator). */
    size_t length() const { return len_; }

    /** @return true if any character could not fit in the buffer. */
    bool truncated() const { return truncated_; }

    /** @return Pointer to the NUL-terminated buffer (or empty string if null/zero-cap). */
    const char* c_str() const {
        return ((buf_ != nullptr) && (cap_ > 0u)) ? buf_ : "";
    }

private:
    char*  buf_;
    size_t cap_;
    size_t len_{0u};
    bool   truncated_{false};
};

} // namespace ui

#endif /* PLANTER_UI_FORMAT_UTILS_HPP_ */
