#include "loader_format.h"
#include "loader_string.h"
#include <stdint.h>
#include <stdbool.h>

static void reverse(char *str, size_t len) {
    size_t i = 0, j = len - 1;
    while (i < j) {
        char temp = str[i];
        str[i] = str[j];
        str[j] = temp;
        i++;
        j--;
    }
}

static size_t loader_utoa(uintmax_t value, char *str, int base, bool uppercase, int width, char pad_char) {
    size_t i = 0;
    
    if (value == 0) {
        str[i++] = '0';
    } else {
        while (value != 0) {
            int rem = value % base;
            str[i++] = (rem > 9) ? (rem - 10 + (uppercase ? 'A' : 'a')) : (rem + '0');
            value = value / base;
        }
    }
    
    while (i < (size_t)width) {
        str[i++] = pad_char;
    }
    
    str[i] = '\0';
    reverse(str, i);
    return i;
}

static size_t loader_itoa(intmax_t value, char *str, int base, int width, char pad_char) {
    size_t i = 0;
    bool is_negative = false;
    
    if (value == 0) {
        str[i++] = '0';
        while (i < (size_t)width) str[i++] = pad_char;
        str[i] = '\0';
        return i;
    }
    
    if (value < 0 && base == 10) {
        is_negative = true;
        value = -value;
    }
    
    while (value != 0) {
        int rem = value % base;
        str[i++] = (rem > 9) ? (rem - 10 + 'a') : (rem + '0');
        value = value / base;
    }
    
    if (is_negative && pad_char == '0') {
        while (i < (size_t)(width - 1)) {
            str[i++] = pad_char;
        }
        str[i++] = '-';
    } else {
        if (is_negative) {
            str[i++] = '-';
        }
        while (i < (size_t)width) {
            str[i++] = pad_char;
        }
    }
    
    str[i] = '\0';
    reverse(str, i);
    return i;
}

int loader_vsnprintf(char *str, size_t size, const char *format, va_list ap) {
    if (size == 0) return 0;
    
    size_t count = 0;
    const char *p = format;
    char num_buf[64];
    
    while (*p && count < size - 1) {
        if (*p != '%') {
            str[count++] = *p++;
            continue;
        }
        
        p++; // skip '%'
        if (*p == '\0') break;
        
        char pad_char = ' ';
        int width = 0;
        bool is_long = false;
        bool is_long_long = false;
        bool is_size_t = false;
        
        if (*p == '0') {
            pad_char = '0';
            p++;
        }
        
        while (*p >= '0' && *p <= '9') {
            width = width * 10 + (*p - '0');
            p++;
        }
        
        if (*p == 'l') {
            is_long = true;
            p++;
            if (*p == 'l') {
                is_long_long = true;
                p++;
            }
        } else if (*p == 'z') {
            is_size_t = true;
            p++;
        }
        
        switch (*p) {
            case 'c': {
                char c = (char)va_arg(ap, int);
                str[count++] = c;
                break;
            }
            case 's': {
                const char *s = va_arg(ap, const char *);
                if (!s) s = "(null)";
                while (*s && count < size - 1) {
                    str[count++] = *s++;
                }
                break;
            }
            case 'd':
            case 'i': {
                intmax_t val;
                if (is_size_t) val = (intmax_t)va_arg(ap, size_t);
                else if (is_long_long) val = va_arg(ap, long long);
                else if (is_long) val = va_arg(ap, long);
                else val = va_arg(ap, int);
                
                size_t len = loader_itoa(val, num_buf, 10, width, pad_char);
                for (size_t i = 0; i < len && count < size - 1; i++) {
                    str[count++] = num_buf[i];
                }
                break;
            }
            case 'u': {
                uintmax_t val;
                if (is_size_t) val = va_arg(ap, size_t);
                else if (is_long_long) val = va_arg(ap, unsigned long long);
                else if (is_long) val = va_arg(ap, unsigned long);
                else val = va_arg(ap, unsigned int);
                
                size_t len = loader_utoa(val, num_buf, 10, false, width, pad_char);
                for (size_t i = 0; i < len && count < size - 1; i++) {
                    str[count++] = num_buf[i];
                }
                break;
            }
            case 'x':
            case 'X':
            case 'p': {
                uintmax_t val;
                if (*p == 'p') {
                    val = (uintptr_t)va_arg(ap, void *);
                    if (count + 2 < size) {
                        str[count++] = '0';
                        str[count++] = 'x';
                    }
                } else if (is_size_t) {
                    val = va_arg(ap, size_t);
                } else if (is_long_long) {
                    val = va_arg(ap, unsigned long long);
                } else if (is_long) {
                    val = va_arg(ap, unsigned long);
                } else {
                    val = va_arg(ap, unsigned int);
                }
                
                size_t len = loader_utoa(val, num_buf, 16, (*p == 'X'), width, pad_char);
                for (size_t i = 0; i < len && count < size - 1; i++) {
                    str[count++] = num_buf[i];
                }
                break;
            }
            case '%': {
                str[count++] = '%';
                break;
            }
            default: {
                str[count++] = '%';
                if (count < size - 1) str[count++] = *p;
                break;
            }
        }
        p++;
    }
    
    str[count] = '\0';
    return count;
}
