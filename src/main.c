#include <stdio.h>

#include "uci.h"

int main(void) {
    /* Indispensable : sans ca, les reponses UCI restent dans le buffer
     * quand stdout est un tuyau et l'interface attend indefiniment. */
    setvbuf(stdout, NULL, _IONBF, 0);
    setvbuf(stdin, NULL, _IONBF, 0);

    uci_loop();
    return 0;
}
