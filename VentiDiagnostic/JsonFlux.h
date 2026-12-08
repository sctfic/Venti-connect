#pragma once

#include <cmath>
#include <cstddef>
#include <cstdlib>

// Incremental JSON reader. Only values selected by the caller need a destination buffer.
class JsonStream {
    using Read = int (*)(void *, char *, size_t);
    Read readChunk;
    void *context;
    char buffer[768];
    size_t cursor = 0, end = 0;
    int inputEnd = 1;

    int peek() {
        if (cursor == end && inputEnd > 0) {
            inputEnd = readChunk(context, buffer, sizeof(buffer));
            cursor = 0;
            end = inputEnd > 0 ? size_t(inputEnd) : 0;
        }
        return cursor < end ? static_cast<unsigned char>(buffer[cursor]) : -1;
    }

    int next() {
        const int c = peek();
        if (c >= 0) ++cursor;
        return c;
    }

    static bool digit(int c) { return c >= '0' && c <= '9'; }

    int hexQuad() {
        int value = 0;
        for (unsigned i = 0; i < 4; ++i) {
            const int c = next();
            if (digit(c)) value = 16 * value + c - '0';
            else if (c >= 'a' && c <= 'f') value = 16 * value + c - 'a' + 10;
            else if (c >= 'A' && c <= 'F') value = 16 * value + c - 'A' + 10;
            else return -1;
        }
        return value;
    }

    bool literal(const char *text) {
        for (; *text; ++text) if (next() != *text) return false;
        return true;
    }

public:
    JsonStream(Read read, void *source) : readChunk(read), context(source) {}

    bool begin() { return peek() != 0xEF || (next() == 0xEF && next() == 0xBB && next() == 0xBF); }

    int token() {
        int c;
        while ((c = peek()) == ' ' || c == '\r' || c == '\n' || c == '\t') ++cursor;
        return c;
    }

    bool finished() { return token() < 0 && inputEnd == 0; }

    bool take(int expected) {
        if (token() != expected) return false;
        ++cursor;
        return true;
    }

    bool string(char *text = nullptr, size_t capacity = 0) {
        if (!take('"')) return false;
        size_t used = 0;
        const auto append = [&](int byte) {
            if (text && used + 1 < capacity) text[used] = byte ? char(byte) : '\1';
            ++used;
        };
        for (;;) {
            int c = next();
            if (c == '"') {
                if (text && capacity) text[used < capacity ? used : 0] = '\0';
                return true;
            }
            if (c < 0x20) return false;
            if (c == '\\') {
                c = next();
                if (c == 'u') {
                    c = hexQuad();
                    if (c < 0 || (c >= 0xDC00 && c <= 0xDFFF)) return false;
                    if (c >= 0xD800 && c <= 0xDBFF) {
                        if (next() != '\\' || next() != 'u') return false;
                        const int low = hexQuad();
                        if (low < 0xDC00 || low > 0xDFFF) return false;
                        c = 0x10000 + ((c - 0xD800) << 10) + low - 0xDC00;
                    }
                    if (c >= 0x10000) {
                        append(0xF0 | (c >> 18));
                        append(0x80 | ((c >> 12) & 0x3F));
                    } else if (c >= 0x800) append(0xE0 | (c >> 12));
                    if (c >= 0x800) append(0x80 | ((c >> 6) & 0x3F));
                    else if (c >= 0x80) append(0xC0 | (c >> 6));
                    append(c >= 0x80 ? 0x80 | (c & 0x3F) : c);
                    continue;
                } else if (c == 'b' || c == 'f' || c == 'n' || c == 'r' || c == 't') {
                    c = 1;
                } else if (c != '"' && c != '\\' && c != '/') return false;
            }
            append(c);
        }
    }

    bool number(double *value = nullptr) {
        char text[64];
        size_t used = 0;
        const auto append = [&] {
            const int c = next();
            if (value && used + 1 < sizeof(text)) text[used] = char(c);
            ++used;
        };
        if (peek() == '-') append();
        if (!digit(peek())) return false;
        if (peek() == '0') append();
        else while (digit(peek())) append();
        if (peek() == '.') {
            append();
            if (!digit(peek())) return false;
            while (digit(peek())) append();
        }
        if (peek() == 'e' || peek() == 'E') {
            append();
            if (peek() == '+' || peek() == '-') append();
            if (!digit(peek())) return false;
            while (digit(peek())) append();
        }
        if (value) {
            if (used < sizeof(text)) {
                text[used] = '\0';
                *value = std::strtod(text, nullptr);
            } else *value = NAN;
        }
        return true;
    }

    template <class Member>
    bool object(Member member) {
        if (!take('{')) return false;
        if (take('}')) return true;
        do {
            char key[32];
            if (!string(key, sizeof(key)) || !take(':') || !member(key)) return false;
        } while (take(','));
        return take('}');
    }

    template <class Element>
    bool array(Element element) {
        if (!take('[')) return false;
        if (take(']')) return true;
        do {
            if (!element()) return false;
        } while (take(','));
        return take(']');
    }

    bool truth(bool &value) {
        value = token() == 't';
        return value ? literal("true") : skip(1);
    }

    bool skip(unsigned depth) {
        const int c = token();
        if (c == '{' || c == '[') {
            if (depth >= 12) return false;
            if (c == '{') return object([&](const char *) { return skip(depth + 1); });
            return array([&] { return skip(depth + 1); });
        }
        if (c == '"') return string();
        if (c == 't') return literal("true");
        if (c == 'f') return literal("false");
        if (c == 'n') return literal("null");
        return number();
    }
};
