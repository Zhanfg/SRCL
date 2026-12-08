// SPDX-License-Identifier: GPL-2.0-only
#include <linux/module.h>
#include <linux/miscdevice.h>
#include <linux/fs.h>
#include <linux/uaccess.h>
#include "srcl_probe.h"

static long srcl_probe_ioctl(struct file *file, unsigned int cmd, unsigned long arg)
{
    struct srcl_probe_info info = {
        .version = SRCL_PROBE_VERSION,
        .size = sizeof(info),
    };

    if (cmd != SRCL_PROBE_INFO)
        return -ENOTTY;
    if (copy_to_user((void __user *)arg, &info, sizeof(info)))
        return -EFAULT;
    return 0;
}

static const struct file_operations srcl_probe_fops = {
    .owner = THIS_MODULE,
    .unlocked_ioctl = srcl_probe_ioctl,
    .llseek = no_llseek,
};

static struct miscdevice srcl_probe_dev = {
    .minor = MISC_DYNAMIC_MINOR,
    .name = "srcl_probe",
    .fops = &srcl_probe_fops,
    .mode = 0600,
};

static int __init srcl_probe_init(void)
{
    return misc_register(&srcl_probe_dev);
}

static void __exit srcl_probe_exit(void)
{
    misc_deregister(&srcl_probe_dev);
}
module_init(srcl_probe_init);
module_exit(srcl_probe_exit);
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("SRCL read-only version handshake probe");
