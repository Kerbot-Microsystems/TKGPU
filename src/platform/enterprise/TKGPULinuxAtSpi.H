#ifndef TKGPU_LINUX_ATSPI_H
#define TKGPU_LINUX_ATSPI_H

/* Dynamic libdbus-1 AT-SPI2 accessibility bus bridge (zero static dependency). */
const char *tg_atspi_status(void);
int tg_atspi_announce(const char *text);

#endif
