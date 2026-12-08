/* SPDX-License-Identifier: GPL-2.0-only */
#include <fcntl.h>
#include <stdio.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include "srcl_probe.h"
int main(void)
{
    int fd=open("/dev/srcl_probe",O_RDONLY);
    if(fd<0) {perror("open");return 1;}
    struct srcl_probe_info info={0};
    int rc=ioctl(fd,SRCL_PROBE_INFO,&info);
    close(fd);
    if(rc<0) {perror("ioctl");return 1;}
    if(info.version!=SRCL_PROBE_VERSION || info.size!=sizeof(info) ||
       info.features || info.reserved) return 1;
    puts("PASS: read-only ABI handshake");
    return 0;
}
