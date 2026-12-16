#include <stdlib.h>
#include <time.h>
#include "general.h"

void generate_uuid(char *uuid_str) {
    static int seeded = 0;
    if (!seeded) {
        srand((unsigned int)time(NULL)); // Imposta il seed randomico solo la prima volta
        seeded = 1;
    }
    const char *chars = "0123456789abcdef";
    for (int i = 0; i < 36; i++) {
        if (i == 8 || i == 13 || i == 18 || i == 23) {
            uuid_str[i] = '-';
        } else if (i == 14) {
            uuid_str[i] = '4'; // UUID Versione 4
        } else if (i == 19) {
            uuid_str[i] = chars[(rand() % 4) + 8];
        } else {
            uuid_str[i] = chars[rand() % 16];
        }
    }
    uuid_str[36] = '\0';
}