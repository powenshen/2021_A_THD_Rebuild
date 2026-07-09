#include "thd_app.h"

int main(void)
{
    thd_app_init();

    while (1) {
        thd_app_run();
    }
}

