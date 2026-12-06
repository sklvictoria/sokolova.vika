#include <linux/init.h>
#include <linux/kernel.h>
#include <linux/ktime.h>
#include <linux/module.h>
#include <linux/proc_fs.h>
#include <linux/uaccess.h>
#include <linux/version.h>

static struct proc_dir_entry *proc_file;

static ssize_t tsulab_read(struct file *file, char __user *buffer,
                           size_t count, loff_t *offset)
{
    const time64_t new_year = 1798761600;
    time64_t now = ktime_get_real_seconds();
    char message[64];
    size_t length;

    if (*offset != 0)
        return 0;

    length = scnprintf(message, sizeof(message),
                       "Seconds until New Year 2027: %lld\n",
                       (long long)(now < new_year ? new_year - now : 0));
    length = min(length, count);

    if (copy_to_user(buffer, message, length))
        return -EFAULT;

    *offset += length;
    return length;
}

#if LINUX_VERSION_CODE >= KERNEL_VERSION(5, 6, 0)
static const struct proc_ops tsulab_ops = {
    .proc_read = tsulab_read,
};
#else
static const struct file_operations tsulab_ops = {
    .read = tsulab_read,
};
#endif

static int __init tsulab_init(void)
{
    proc_file = proc_create("tsulab", 0444, NULL, &tsulab_ops);
    if (!proc_file)
        return -ENOMEM;

    pr_info("Welcome to the Tomsk State University\n");
    return 0;
}

static void __exit tsulab_exit(void)
{
    proc_remove(proc_file);
    pr_info("Tomsk State University forever!\n");
}

module_init(tsulab_init);
module_exit(tsulab_exit);
MODULE_LICENSE("GPL");
