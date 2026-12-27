/* Restarting the console, so that the new boot logo can be seen right away. */
#pragma once

/* Asks the system to reboot. Returns 0 if it was accepted, -1 otherwise. */
int bsnx_reboot(void);
