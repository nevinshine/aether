#include "loader_sort.h"
#include <stdint.h>

void loader_insertion_sort(void *base, size_t nmemb, size_t size, int (*compar)(const void *, const void *)) {
    uint8_t *arr = (uint8_t *)base;
    uint8_t temp[256]; /* Sufficiently large for our small structs */

    for (size_t i = 1; i < nmemb; i++) {
        /* Copy arr[i] to temp */
        for (size_t k = 0; k < size; k++) {
            temp[k] = arr[i * size + k];
        }

        size_t j = i;
        while (j > 0 && compar(&arr[(j - 1) * size], temp) > 0) {
            /* Move arr[j-1] to arr[j] */
            for (size_t k = 0; k < size; k++) {
                arr[j * size + k] = arr[(j - 1) * size + k];
            }
            j--;
        }

        /* Move temp to arr[j] */
        for (size_t k = 0; k < size; k++) {
            arr[j * size + k] = temp[k];
        }
    }
}
