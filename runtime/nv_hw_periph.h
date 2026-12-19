/* nv_hw_periph.h - peripheral and embedded hardware I/O (PCI, USB, Serial/UART, GPIO, I2C, SPI).
 * Part of the Novus runtime; included by nv_hardware.h. */
#ifndef NV_HW_PERIPH_H
#define NV_HW_PERIPH_H

#ifndef _WIN32
#include <termios.h>
#endif

/* ------------------------------------------------------------------ */
/* PCI & USB device enumeration                                        */
/* ------------------------------------------------------------------ */

static nv nv_hw_pci_devices(void) {
    nv list = nv_arr();
#ifdef __linux__
    DIR *dir = opendir("/sys/bus/pci/devices");
    if (dir) {
        struct dirent *ent;
        while ((ent = readdir(dir)) != 0) {
            char p[512], vid[64] = "", did[64] = "", cls[64] = "", drv[128] = "", uev[1024] = "";
            if (ent->d_name[0] == '.') {
                continue;
            }
            snprintf(p, sizeof(p), "/sys/bus/pci/devices/%s/vendor", ent->d_name);
            if (!nv_hw_read_trimmed(p, vid, sizeof(vid))) {
                continue;
            }
            snprintf(p, sizeof(p), "/sys/bus/pci/devices/%s/device", ent->d_name);
            nv_hw_read_trimmed(p, did, sizeof(did));
            snprintf(p, sizeof(p), "/sys/bus/pci/devices/%s/class", ent->d_name);
            nv_hw_read_trimmed(p, cls, sizeof(cls));
            snprintf(p, sizeof(p), "/sys/bus/pci/devices/%s/uevent", ent->d_name);
            if (nv_hw_read_small_file(p, uev, sizeof(uev))) {
                char *dp = strstr(uev, "DRIVER=");
                if (dp) {
                    char *nl = strchr(dp + 7, '\n');
                    size_t dlen = nl ? (size_t)(nl - (dp + 7)) : strlen(dp + 7);
                    if (dlen >= sizeof(drv)) dlen = sizeof(drv) - 1;
                    memcpy(drv, dp + 7, dlen);
                    drv[dlen] = 0;
                }
            }
            snprintf(p, sizeof(p), "/sys/bus/pci/devices/%s", ent->d_name);
            {
                nv d = nv_map();
                nv_map_set_static(d->m, "slot", nv_str(ent->d_name));
                nv_map_set_static(d->m, "vendorId", nv_str(vid));
                nv_map_set_static(d->m, "deviceId", nv_str(did));
                nv_map_set_static(d->m, "classCode", nv_str(cls));
                nv_map_set_static(d->m, "driver", nv_str(drv));
                nv_map_set_static(d->m, "path", nv_str(p));
                nv_arr_push(list->a, d);
            }
        }
        closedir(dir);
    }
#endif
    return list;
}

static nv nv_hw_usb_devices(void) {
    nv list = nv_arr();
#ifdef __linux__
    DIR *dir = opendir("/sys/bus/usb/devices");
    if (dir) {
        struct dirent *ent;
        while ((ent = readdir(dir)) != 0) {
            char p[512], vid[64] = "", pid[64] = "", mfr[128] = "", prod[128] = "", ser[128] = "", spd[64] = "";
            long long bus = 0, addr = 0;
            if (ent->d_name[0] == '.' || strchr(ent->d_name, ':') != 0) {
                continue;
            }
            snprintf(p, sizeof(p), "/sys/bus/usb/devices/%s/idVendor", ent->d_name);
            if (!nv_hw_read_trimmed(p, vid, sizeof(vid))) {
                continue;
            }
            snprintf(p, sizeof(p), "/sys/bus/usb/devices/%s/idProduct", ent->d_name);
            nv_hw_read_trimmed(p, pid, sizeof(pid));
            snprintf(p, sizeof(p), "/sys/bus/usb/devices/%s/manufacturer", ent->d_name);
            nv_hw_read_trimmed(p, mfr, sizeof(mfr));
            snprintf(p, sizeof(p), "/sys/bus/usb/devices/%s/product", ent->d_name);
            nv_hw_read_trimmed(p, prod, sizeof(prod));
            snprintf(p, sizeof(p), "/sys/bus/usb/devices/%s/serial", ent->d_name);
            nv_hw_read_trimmed(p, ser, sizeof(ser));
            snprintf(p, sizeof(p), "/sys/bus/usb/devices/%s/speed", ent->d_name);
            nv_hw_read_trimmed(p, spd, sizeof(spd));
            snprintf(p, sizeof(p), "/sys/bus/usb/devices/%s/busnum", ent->d_name);
            bus = nv_hw_read_ll(p, 0);
            snprintf(p, sizeof(p), "/sys/bus/usb/devices/%s/devnum", ent->d_name);
            addr = nv_hw_read_ll(p, 0);
            snprintf(p, sizeof(p), "/sys/bus/usb/devices/%s", ent->d_name);
            {
                nv d = nv_map();
                nv_map_set_static(d->m, "bus", nv_int(bus));
                nv_map_set_static(d->m, "address", nv_int(addr));
                nv_map_set_static(d->m, "vendorId", nv_str(vid));
                nv_map_set_static(d->m, "productId", nv_str(pid));
                nv_map_set_static(d->m, "manufacturer", nv_str(mfr));
                nv_map_set_static(d->m, "product", nv_str(prod));
                nv_map_set_static(d->m, "serial", nv_str(ser));
                nv_map_set_static(d->m, "speed", nv_str(spd));
                nv_map_set_static(d->m, "path", nv_str(p));
                nv_arr_push(list->a, d);
            }
        }
        closedir(dir);
    }
#endif
    return list;
}

/* ------------------------------------------------------------------ */
/* Serial / UART                                                       */
/* ------------------------------------------------------------------ */

static nv nv_hw_serial_ports(void) {
    nv list = nv_arr();
#ifdef _WIN32
    {
        int i;
        char target[256];
        for (i = 1; i <= 256; i++) {
            char name[32];
            snprintf(name, sizeof(name), "COM%d", i);
            if (QueryDosDeviceA(name, target, sizeof(target)) > 0) {
                nv_arr_push(list->a, nv_str(name));
            }
        }
    }
#else
    {
        DIR *dir = opendir("/dev");
        if (dir) {
            struct dirent *ent;
            while ((ent = readdir(dir)) != 0) {
                const char *n = ent->d_name;
                int match;
#ifdef __APPLE__
                match = (strncmp(n, "cu.", 3) == 0);
#else
                match = (strncmp(n, "ttyUSB", 6) == 0 || strncmp(n, "ttyACM", 6) == 0 ||
                         strncmp(n, "ttyAMA", 6) == 0 || strncmp(n, "ttyS", 4) == 0 ||
                         strncmp(n, "rfcomm", 6) == 0);
#endif
                if (match) {
                    char full[300];
                    snprintf(full, sizeof(full), "/dev/%s", n);
                    nv_arr_push(list->a, nv_str(full));
                }
            }
            closedir(dir);
        }
    }
#endif
    return list;
}

#ifndef _WIN32
static speed_t nv_hw_baud_flag(long long baud) {
    switch (baud) {
    case 9600: return B9600;
    case 19200: return B19200;
    case 38400: return B38400;
    case 57600: return B57600;
    case 115200: return B115200;
#ifdef B230400
    case 230400: return B230400;
#endif
#ifdef B460800
    case 460800: return B460800;
#endif
#ifdef B921600
    case 921600: return B921600;
#endif
    default: return B115200;
    }
}
#endif

static int nv_hw_serial_apply(NvHwHandle *hh, long long baud, long long data_bits, const char *parity, long long stop_bits) {
#ifdef _WIN32
    DCB dcb;
    COMMTIMEOUTS timeouts;
    memset(&dcb, 0, sizeof(dcb));
    dcb.DCBlength = sizeof(dcb);
    if (!GetCommState(hh->h, &dcb)) {
        nv_hw_set_errno("GetCommState");
        return 0;
    }
    dcb.BaudRate = (DWORD)baud;
    dcb.ByteSize = (BYTE)(data_bits >= 5 && data_bits <= 8 ? data_bits : 8);
    dcb.Parity = NOPARITY;
    if (parity && (parity[0] == 'e' || parity[0] == 'E')) dcb.Parity = EVENPARITY;
    else if (parity && (parity[0] == 'o' || parity[0] == 'O')) dcb.Parity = ODDPARITY;
    dcb.StopBits = (stop_bits == 2) ? TWOSTOPBITS : ONESTOPBIT;
    if (!SetCommState(hh->h, &dcb)) {
        nv_hw_set_errno("SetCommState");
        return 0;
    }
    memset(&timeouts, 0, sizeof(timeouts));
    timeouts.ReadIntervalTimeout = 50;
    timeouts.ReadTotalTimeoutConstant = 100;
    timeouts.WriteTotalTimeoutConstant = 100;
    SetCommTimeouts(hh->h, &timeouts);
    return 1;
#else
    struct termios tty;
    speed_t spd = nv_hw_baud_flag(baud);
    memset(&tty, 0, sizeof(tty));
    if (tcgetattr(hh->fd, &tty) != 0) {
        nv_hw_set_errno("tcgetattr");
        return 0;
    }
    cfsetospeed(&tty, spd);
    cfsetispeed(&tty, spd);
    tty.c_cflag &= (tcflag_t)~(PARENB | PARODD | CSTOPB | CSIZE);
    if (data_bits == 5) tty.c_cflag |= CS5;
    else if (data_bits == 6) tty.c_cflag |= CS6;
    else if (data_bits == 7) tty.c_cflag |= CS7;
    else tty.c_cflag |= CS8;
    if (parity && (parity[0] == 'e' || parity[0] == 'E')) {
        tty.c_cflag |= PARENB;
    } else if (parity && (parity[0] == 'o' || parity[0] == 'O')) {
        tty.c_cflag |= (PARENB | PARODD);
    }
    if (stop_bits == 2) {
        tty.c_cflag |= CSTOPB;
    }
    tty.c_cflag |= (CLOCAL | CREAD);
    tty.c_lflag &= (tcflag_t)~(ICANON | ECHO | ECHOE | ISIG);
    tty.c_iflag &= (tcflag_t)~(IXON | IXOFF | IXANY | ICRNL | INLCR);
    tty.c_oflag &= (tcflag_t)~OPOST;
    tty.c_cc[VMIN] = 0;
    tty.c_cc[VTIME] = 1;
    if (tcsetattr(hh->fd, TCSANOW, &tty) != 0) {
        nv_hw_set_errno("tcsetattr");
        return 0;
    }
    return 1;
#endif
}

static nv nv_hw_serial_open(nv port, nv baud) {
    const char *path = nv_display(port);
    int id;
    NvHwHandle *hh;
    nv_hw_clear_err();
    id = nv_hw_alloc_handle(1);
    if (id < 0) {
        return nv_int(-1);
    }
    hh = &nv_hw_handles[id];
#ifdef _WIN32
    {
        char full[300];
        if (strncmp(path, "\\\\.\\", 4) == 0) {
            snprintf(full, sizeof(full), "%s", path);
        } else {
            snprintf(full, sizeof(full), "\\\\.\\%s", path);
        }
        hh->h = CreateFileA(full, GENERIC_READ | GENERIC_WRITE, 0, 0, OPEN_EXISTING, 0, 0);
        if (hh->h == INVALID_HANDLE_VALUE) {
            nv_hw_set_errno("serialOpen");
            nv_hw_free_handle(id);
            return nv_int(-1);
        }
    }
#else
#ifdef O_CLOEXEC
    hh->fd = open(path, O_RDWR | O_NOCTTY | O_NONBLOCK | O_CLOEXEC);
#else
    hh->fd = open(path, O_RDWR | O_NOCTTY | O_NONBLOCK);
#endif
    if (hh->fd < 0) {
        nv_hw_set_errno("serialOpen");
        nv_hw_free_handle(id);
        return nv_int(-1);
    }
#endif
    if (!nv_hw_serial_apply(hh, nv_as_int(baud), 8, "N", 1)) {
#ifdef _WIN32
        CloseHandle(hh->h);
#else
        close(hh->fd);
#endif
        nv_hw_free_handle(id);
        return nv_int(-1);
    }
    return nv_int(id);
}

static nv nv_hw_serial_config(nv id, nv baud, nv dataBits, nv parity, nv stopBits) {
    NvHwHandle *hh = nv_hw_get_handle(nv_as_int(id), 1);
    nv_hw_clear_err();
    if (!hh) {
        return nv_bool(0);
    }
    return nv_bool(nv_hw_serial_apply(hh, nv_as_int(baud), nv_as_int(dataBits), nv_display(parity), nv_as_int(stopBits)));
}

static nv nv_hw_serial_read(nv id, nv maxBytes, nv timeoutMs) {
    NvHwHandle *hh = nv_hw_get_handle(nv_as_int(id), 1);
    long long maxb = nv_as_int(maxBytes);
    long long tmo = nv_as_int(timeoutMs);
    char *buf;
    nv_hw_clear_err();
    if (!hh || maxb <= 0) {
        return nv_str("");
    }
    if (maxb > 1048576) {
        maxb = 1048576;
    }
    buf = (char *)nv_alloc_atomic((size_t)maxb + 1);
#ifdef _WIN32
    {
        COMMTIMEOUTS to;
        DWORD rd = 0;
        memset(&to, 0, sizeof(to));
        to.ReadIntervalTimeout = 10;
        to.ReadTotalTimeoutConstant = (DWORD)(tmo > 0 ? tmo : 1);
        SetCommTimeouts(hh->h, &to);
        if (!ReadFile(hh->h, buf, (DWORD)maxb, &rd, 0)) {
            nv_hw_set_errno("serialRead");
            return nv_str("");
        }
        buf[rd] = 0;
        return nv_str_own(buf, (int)rd);
    }
#else
    {
        struct pollfd pfd;
        ssize_t rd;
        pfd.fd = hh->fd;
        pfd.events = POLLIN;
        pfd.revents = 0;
        if (poll(&pfd, 1, (int)(tmo < 0 ? 0 : tmo)) <= 0) {
            return nv_str("");
        }
        rd = read(hh->fd, buf, (size_t)maxb);
        if (rd <= 0) {
            if (rd < 0 && errno != EAGAIN && errno != EWOULDBLOCK) {
                nv_hw_set_errno("serialRead");
            }
            return nv_str("");
        }
        buf[rd] = 0;
        return nv_str_own(buf, (int)rd);
    }
#endif
}

static nv nv_hw_serial_write(nv id, nv data) {
    NvHwHandle *hh = nv_hw_get_handle(nv_as_int(id), 1);
    int len = 0;
    const char *p = nv_bin(data, &len);
    nv_hw_clear_err();
    if (!hh) {
        return nv_int(-1);
    }
#ifdef _WIN32
    {
        DWORD wr = 0;
        if (!WriteFile(hh->h, p, (DWORD)len, &wr, 0)) {
            nv_hw_set_errno("serialWrite");
            return nv_int(-1);
        }
        return nv_int((long long)wr);
    }
#else
    {
        ssize_t wr = write(hh->fd, p, (size_t)len);
        if (wr < 0) {
            nv_hw_set_errno("serialWrite");
            return nv_int(-1);
        }
        return nv_int((long long)wr);
    }
#endif
}

static nv nv_hw_serial_close(nv id) {
    NvHwHandle *hh = nv_hw_get_handle(nv_as_int(id), 1);
    nv_hw_clear_err();
    if (!hh) {
        return nv_bool(0);
    }
#ifdef _WIN32
    CloseHandle(hh->h);
#else
    close(hh->fd);
#endif
    nv_hw_free_handle(nv_as_int(id));
    return nv_bool(1);
}

/* ------------------------------------------------------------------ */
/* GPIO (Linux character device /dev/gpiochip* uAPI v1)                */
/* ------------------------------------------------------------------ */

#ifdef __linux__
/* Stable Linux kernel ABI for /dev/gpiochip* (does not require linux/gpio.h). */
typedef struct NvGpioChipInfo {
    char name[32];
    char label[32];
    uint32_t lines;
} NvGpioChipInfo;

typedef struct NvGpioHandleReq {
    uint32_t lineoffsets[64];
    uint32_t flags;
    uint8_t default_values[64];
    char consumer_label[32];
    uint32_t lines;
    int fd;
} NvGpioHandleReq;

typedef struct NvGpioHandleData {
    uint8_t values[64];
} NvGpioHandleData;

#define NV_GPIO_GET_CHIPINFO_IOCTL _IOR(0xB4, 0x01, NvGpioChipInfo)
#define NV_GPIO_GET_LINEHANDLE_IOCTL _IOWR(0xB4, 0x03, NvGpioHandleReq)
#define NV_GPIOHANDLE_GET_LINE_VALUES_IOCTL _IOWR(0xB4, 0x08, NvGpioHandleData)
#define NV_GPIOHANDLE_SET_LINE_VALUES_IOCTL _IOWR(0xB4, 0x09, NvGpioHandleData)
#define NV_GPIOHANDLE_REQUEST_INPUT (1U << 0)
#define NV_GPIOHANDLE_REQUEST_OUTPUT (1U << 1)
#define NV_GPIOHANDLE_REQUEST_BIAS_PULL_UP (1U << 5)
#define NV_GPIOHANDLE_REQUEST_BIAS_PULL_DOWN (1U << 6)
#endif

static nv nv_hw_gpio_chips(void) {
    nv list = nv_arr();
#ifdef __linux__
    DIR *dir = opendir("/dev");
    if (dir) {
        struct dirent *ent;
        while ((ent = readdir(dir)) != 0) {
            if (strncmp(ent->d_name, "gpiochip", 8) == 0) {
                char full[300];
                int fd;
                snprintf(full, sizeof(full), "/dev/%s", ent->d_name);
                fd = open(full, O_RDONLY);
                if (fd >= 0) {
                    NvGpioChipInfo info;
                    memset(&info, 0, sizeof(info));
                    if (ioctl(fd, NV_GPIO_GET_CHIPINFO_IOCTL, &info) == 0) {
                        nv m = nv_map();
                        nv_map_set_static(m->m, "path", nv_str(full));
                        nv_map_set_static(m->m, "name", nv_str(info.name));
                        nv_map_set_static(m->m, "label", nv_str(info.label));
                        nv_map_set_static(m->m, "lines", nv_int((long long)info.lines));
                        nv_arr_push(list->a, m);
                    }
                    close(fd);
                }
            }
        }
        closedir(dir);
    }
#endif
    return list;
}

static nv nv_hw_gpio_open(nv chipPath, nv lineNum, nv mode) {
    nv_hw_clear_err();
#ifdef __linux__
    const char *path = nv_display(chipPath);
    const char *mstr = nv_display(mode);
    int cfd = open(path, O_RDONLY);
    NvGpioHandleReq req;
    int id;
    if (cfd < 0) {
        nv_hw_set_errno("gpioOpen");
        return nv_int(-1);
    }
    memset(&req, 0, sizeof(req));
    req.lineoffsets[0] = (uint32_t)nv_as_int(lineNum);
    req.lines = 1;
    snprintf(req.consumer_label, sizeof(req.consumer_label), "novus");
    if (strcmp(mstr, "out") == 0 || strcmp(mstr, "output") == 0) {
        req.flags = NV_GPIOHANDLE_REQUEST_OUTPUT;
    } else if (strcmp(mstr, "in_pullup") == 0) {
        req.flags = NV_GPIOHANDLE_REQUEST_INPUT | NV_GPIOHANDLE_REQUEST_BIAS_PULL_UP;
    } else if (strcmp(mstr, "in_pulldown") == 0) {
        req.flags = NV_GPIOHANDLE_REQUEST_INPUT | NV_GPIOHANDLE_REQUEST_BIAS_PULL_DOWN;
    } else {
        req.flags = NV_GPIOHANDLE_REQUEST_INPUT;
    }
    if (ioctl(cfd, NV_GPIO_GET_LINEHANDLE_IOCTL, &req) != 0) {
        nv_hw_set_errno("gpioOpen ioctl");
        close(cfd);
        return nv_int(-1);
    }
    close(cfd);
    id = nv_hw_alloc_handle(3);
    if (id < 0) {
        close(req.fd);
        return nv_int(-1);
    }
    nv_hw_handles[id].fd = req.fd;
    return nv_int(id);
#else
    (void)chipPath;
    (void)lineNum;
    (void)mode;
    nv_hw_set_err("gpioOpen", "GPIO character device is only supported on Linux");
    return nv_int(-1);
#endif
}

static nv nv_hw_gpio_read(nv id) {
    nv_hw_clear_err();
#ifdef __linux__
    NvHwHandle *hh = nv_hw_get_handle(nv_as_int(id), 3);
    NvGpioHandleData data;
    if (!hh) {
        return nv_int(-1);
    }
    memset(&data, 0, sizeof(data));
    if (ioctl(hh->fd, NV_GPIOHANDLE_GET_LINE_VALUES_IOCTL, &data) != 0) {
        nv_hw_set_errno("gpioRead");
        return nv_int(-1);
    }
    return nv_int((long long)(data.values[0] ? 1 : 0));
#else
    (void)id;
    nv_hw_set_err("gpioRead", "GPIO not supported on this platform");
    return nv_int(-1);
#endif
}

static nv nv_hw_gpio_write(nv id, nv val) {
    nv_hw_clear_err();
#ifdef __linux__
    NvHwHandle *hh = nv_hw_get_handle(nv_as_int(id), 3);
    NvGpioHandleData data;
    if (!hh) {
        return nv_bool(0);
    }
    memset(&data, 0, sizeof(data));
    data.values[0] = nv_as_int(val) ? 1 : 0;
    if (ioctl(hh->fd, NV_GPIOHANDLE_SET_LINE_VALUES_IOCTL, &data) != 0) {
        nv_hw_set_errno("gpioWrite");
        return nv_bool(0);
    }
    return nv_bool(1);
#else
    (void)id;
    (void)val;
    nv_hw_set_err("gpioWrite", "GPIO not supported on this platform");
    return nv_bool(0);
#endif
}

static nv nv_hw_gpio_close(nv id) {
    nv_hw_clear_err();
#ifdef __linux__
    NvHwHandle *hh = nv_hw_get_handle(nv_as_int(id), 3);
    if (!hh) {
        return nv_bool(0);
    }
    close(hh->fd);
    nv_hw_free_handle(nv_as_int(id));
    return nv_bool(1);
#else
    (void)id;
    return nv_bool(0);
#endif
}

/* ------------------------------------------------------------------ */
/* I2C (Linux /dev/i2c-* uAPI)                                         */
/* ------------------------------------------------------------------ */

#ifdef __linux__
#define NV_I2C_SLAVE 0x0703
#define NV_I2C_RDWR 0x0707
#define NV_I2C_M_RD 0x0001
typedef struct NvI2cMsg {
    uint16_t addr;
    uint16_t flags;
    uint16_t len;
    uint8_t *buf;
} NvI2cMsg;
typedef struct NvI2cRdwrData {
    NvI2cMsg *msgs;
    uint32_t nmsgs;
} NvI2cRdwrData;
#endif

static nv nv_hw_i2c_buses(void) {
    nv list = nv_arr();
#ifdef __linux__
    DIR *dir = opendir("/dev");
    if (dir) {
        struct dirent *ent;
        while ((ent = readdir(dir)) != 0) {
            if (strncmp(ent->d_name, "i2c-", 4) == 0) {
                char full[300];
                snprintf(full, sizeof(full), "/dev/%s", ent->d_name);
                nv_arr_push(list->a, nv_str(full));
            }
        }
        closedir(dir);
    }
#endif
    return list;
}

static nv nv_hw_i2c_open(nv bus, nv addr) {
    nv_hw_clear_err();
#ifdef __linux__
#ifdef O_CLOEXEC
    int fd = open(nv_display(bus), O_RDWR | O_CLOEXEC);
#else
    int fd = open(nv_display(bus), O_RDWR);
#endif
    int a = (int)nv_as_int(addr);
    int id;
    if (fd < 0) {
        nv_hw_set_errno("i2cOpen");
        return nv_int(-1);
    }
    if (ioctl(fd, NV_I2C_SLAVE, a) < 0) {
        nv_hw_set_errno("i2cOpen I2C_SLAVE");
        close(fd);
        return nv_int(-1);
    }
    id = nv_hw_alloc_handle(4);
    if (id < 0) {
        close(fd);
        return nv_int(-1);
    }
    nv_hw_handles[id].fd = fd;
    nv_hw_handles[id].extra = a;
    return nv_int(id);
#else
    (void)bus;
    (void)addr;
    nv_hw_set_err("i2cOpen", "I2C is only supported on Linux");
    return nv_int(-1);
#endif
}

static nv nv_hw_i2c_read(nv id, nv count) {
    nv_hw_clear_err();
#ifdef __linux__
    NvHwHandle *hh = nv_hw_get_handle(nv_as_int(id), 4);
    long long n = nv_as_int(count);
    char *buf;
    ssize_t rd;
    if (!hh || n <= 0) {
        return nv_str("");
    }
    if (n > 65536) n = 65536;
    buf = (char *)nv_alloc_atomic((size_t)n + 1);
    rd = read(hh->fd, buf, (size_t)n);
    if (rd <= 0) {
        if (rd < 0) nv_hw_set_errno("i2cRead");
        return nv_str("");
    }
    buf[rd] = 0;
    return nv_str_own(buf, (int)rd);
#else
    (void)id;
    (void)count;
    nv_hw_set_err("i2cRead", "I2C is only supported on Linux");
    return nv_str("");
#endif
}

static nv nv_hw_i2c_write(nv id, nv data) {
    nv_hw_clear_err();
#ifdef __linux__
    NvHwHandle *hh = nv_hw_get_handle(nv_as_int(id), 4);
    int len = 0;
    const char *p = nv_bin(data, &len);
    ssize_t wr;
    if (!hh) {
        return nv_int(-1);
    }
    wr = write(hh->fd, p, (size_t)len);
    if (wr < 0) {
        nv_hw_set_errno("i2cWrite");
        return nv_int(-1);
    }
    return nv_int((long long)wr);
#else
    (void)id;
    (void)data;
    nv_hw_set_err("i2cWrite", "I2C is only supported on Linux");
    return nv_int(-1);
#endif
}

static nv nv_hw_i2c_write_read(nv id, nv writeData, nv readCount) {
    nv_hw_clear_err();
#ifdef __linux__
    NvHwHandle *hh = nv_hw_get_handle(nv_as_int(id), 4);
    int wlen = 0;
    const char *wp = nv_bin(writeData, &wlen);
    long long rlen = nv_as_int(readCount);
    NvI2cMsg msgs[2];
    NvI2cRdwrData rdwr;
    char *rbuf;
    if (!hh || rlen <= 0) {
        return nv_str("");
    }
    if (rlen > 65536) rlen = 65536;
    rbuf = (char *)nv_alloc_atomic((size_t)rlen + 1);
    msgs[0].addr = (uint16_t)hh->extra;
    msgs[0].flags = 0;
    msgs[0].len = (uint16_t)wlen;
    msgs[0].buf = (uint8_t *)wp;
    msgs[1].addr = (uint16_t)hh->extra;
    msgs[1].flags = NV_I2C_M_RD;
    msgs[1].len = (uint16_t)rlen;
    msgs[1].buf = (uint8_t *)rbuf;
    rdwr.msgs = msgs;
    rdwr.nmsgs = 2;
    if (ioctl(hh->fd, NV_I2C_RDWR, &rdwr) < 0) {
        nv_hw_set_errno("i2cWriteRead");
        return nv_str("");
    }
    rbuf[rlen] = 0;
    return nv_str_own(rbuf, (int)rlen);
#else
    (void)id;
    (void)writeData;
    (void)readCount;
    nv_hw_set_err("i2cWriteRead", "I2C is only supported on Linux");
    return nv_str("");
#endif
}

static nv nv_hw_i2c_close(nv id) {
    nv_hw_clear_err();
#ifdef __linux__
    NvHwHandle *hh = nv_hw_get_handle(nv_as_int(id), 4);
    if (!hh) {
        return nv_bool(0);
    }
    close(hh->fd);
    nv_hw_free_handle(nv_as_int(id));
    return nv_bool(1);
#else
    (void)id;
    return nv_bool(0);
#endif
}

/* ------------------------------------------------------------------ */
/* SPI (Linux /dev/spidev* uAPI)                                       */
/* ------------------------------------------------------------------ */

#ifdef __linux__
typedef struct NvSpiIocTransfer {
    uint64_t tx_buf;
    uint64_t rx_buf;
    uint32_t len;
    uint32_t speed_hz;
    uint16_t delay_usecs;
    uint8_t bits_per_word;
    uint8_t cs_change;
    uint8_t tx_nbits;
    uint8_t rx_nbits;
    uint8_t word_delay_usecs;
    uint8_t pad;
} NvSpiIocTransfer;

#define NV_SPI_IOC_WR_MODE _IOW('k', 1, uint8_t)
#define NV_SPI_IOC_WR_BITS_PER_WORD _IOW('k', 3, uint8_t)
#define NV_SPI_IOC_WR_MAX_SPEED_HZ _IOW('k', 4, uint32_t)
#define NV_SPI_IOC_MESSAGE1 _IOW('k', 0, NvSpiIocTransfer)
#endif

static nv nv_hw_spi_devices(void) {
    nv list = nv_arr();
#ifdef __linux__
    DIR *dir = opendir("/dev");
    if (dir) {
        struct dirent *ent;
        while ((ent = readdir(dir)) != 0) {
            if (strncmp(ent->d_name, "spidev", 6) == 0) {
                char full[300];
                snprintf(full, sizeof(full), "/dev/%s", ent->d_name);
                nv_arr_push(list->a, nv_str(full));
            }
        }
        closedir(dir);
    }
#endif
    return list;
}

static nv nv_hw_spi_open(nv devPath, nv mode, nv speedHz, nv bitsPerWord) {
    nv_hw_clear_err();
#ifdef __linux__
#ifdef O_CLOEXEC
    int fd = open(nv_display(devPath), O_RDWR | O_CLOEXEC);
#else
    int fd = open(nv_display(devPath), O_RDWR);
#endif
    uint8_t m = (uint8_t)nv_as_int(mode);
    uint8_t b = (uint8_t)(nv_as_int(bitsPerWord) > 0 ? nv_as_int(bitsPerWord) : 8);
    uint32_t s = (uint32_t)(nv_as_int(speedHz) > 0 ? nv_as_int(speedHz) : 1000000);
    int id;
    if (fd < 0) {
        nv_hw_set_errno("spiOpen");
        return nv_int(-1);
    }
    if (ioctl(fd, NV_SPI_IOC_WR_MODE, &m) < 0 ||
        ioctl(fd, NV_SPI_IOC_WR_BITS_PER_WORD, &b) < 0 ||
        ioctl(fd, NV_SPI_IOC_WR_MAX_SPEED_HZ, &s) < 0) {
        nv_hw_set_errno("spiOpen ioctl");
        close(fd);
        return nv_int(-1);
    }
    id = nv_hw_alloc_handle(5);
    if (id < 0) {
        close(fd);
        return nv_int(-1);
    }
    nv_hw_handles[id].fd = fd;
    nv_hw_handles[id].extra = (int)s;
    nv_hw_handles[id].extra2 = (int)b;
    return nv_int(id);
#else
    (void)devPath;
    (void)mode;
    (void)speedHz;
    (void)bitsPerWord;
    nv_hw_set_err("spiOpen", "SPI is only supported on Linux");
    return nv_int(-1);
#endif
}

static nv nv_hw_spi_transfer(nv id, nv txData) {
    nv_hw_clear_err();
#ifdef __linux__
    NvHwHandle *hh = nv_hw_get_handle(nv_as_int(id), 5);
    int len = 0;
    const char *tx = nv_bin(txData, &len);
    char *rx;
    NvSpiIocTransfer tr;
    if (!hh || len <= 0) {
        return nv_str("");
    }
    rx = (char *)nv_alloc_atomic((size_t)len + 1);
    memset(rx, 0, (size_t)len + 1);
    memset(&tr, 0, sizeof(tr));
    tr.tx_buf = (uint64_t)(uintptr_t)tx;
    tr.rx_buf = (uint64_t)(uintptr_t)rx;
    tr.len = (uint32_t)len;
    tr.speed_hz = (uint32_t)hh->extra;
    tr.bits_per_word = (uint8_t)(hh->extra2 > 0 ? hh->extra2 : 8);
    if (ioctl(hh->fd, NV_SPI_IOC_MESSAGE1, &tr) < 0) {
        nv_hw_set_errno("spiTransfer");
        return nv_str("");
    }
    return nv_str_own(rx, len);
#else
    (void)id;
    (void)txData;
    nv_hw_set_err("spiTransfer", "SPI is only supported on Linux");
    return nv_str("");
#endif
}

static nv nv_hw_spi_close(nv id) {
    nv_hw_clear_err();
#ifdef __linux__
    NvHwHandle *hh = nv_hw_get_handle(nv_as_int(id), 5);
    if (!hh) {
        return nv_bool(0);
    }
    close(hh->fd);
    nv_hw_free_handle(nv_as_int(id));
    return nv_bool(1);
#else
    (void)id;
    return nv_bool(0);
#endif
}

#endif /* NV_HW_PERIPH_H */
