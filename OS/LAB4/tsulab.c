#include <linux/init.h>
#include <linux/module.h>
#include <linux/proc_fs.h>
#include <linux/seq_file.h>
#include <linux/delay.h>
#include <linux/workqueue.h>
#include <linux/mutex.h>
#include <linux/random.h>
#include <linux/version.h>
#include <linux/uaccess.h>

struct my_work {
    struct work_struct work;
    int id;
    int stages;
    int current_stage;
    bool cancel;
    struct list_head list;
};

static struct workqueue_struct *my_wq;
static LIST_HEAD(work_list);
static DEFINE_MUTEX(list_lock);
static struct proc_dir_entry *proc_entry;
static int work_counter = 0;
static bool is_unloading = false;

static void work_handler(struct work_struct *w) {
    struct my_work *item = container_of(w, struct my_work, work);
    
    for (int i = 0; i < item->stages; i++) {
        if (item->cancel) {
            pr_info("Work %d canceled at stage %d/%d\n", item->id, i, item->stages);
            return;
        }
        
        pr_info("Work %d: stage %d/%d\n", item->id, i + 1, item->stages);
        msleep(1000);
        item->current_stage = i + 1;
    }
    pr_info("Work %d finished\n", item->id);
}

static int proc_show(struct seq_file *m, void *v) {
    struct my_work *item;
    mutex_lock(&list_lock);
    list_for_each_entry(item, &work_list, list) {
        seq_printf(m, "Work %d: %d/%d stages%s\n",
                   item->id, item->current_stage, item->stages,
                   item->cancel ? " (cancelling)" : "");
    }
    mutex_unlock(&list_lock);
    return 0;
}

static int proc_open(struct inode *i, struct file *f) {
    return single_open(f, proc_show, NULL);
}

static ssize_t proc_write(struct file *f, const char __user *buf, size_t count, loff_t *off) {
    char kbuf[32];
    int stages;

    if (count > sizeof(kbuf) - 1) return -EINVAL;
    if (copy_from_user(kbuf, buf, count)) return -EFAULT;
    kbuf[count] = '\0';

    if (sscanf(kbuf, "start %d", &stages) == 1 && stages > 0) {
        struct my_work *item = kmalloc(sizeof(*item), GFP_KERNEL);
        if (!item) return -ENOMEM;

        item->id = ++work_counter;
        item->stages = stages;
        item->current_stage = 0;
        item->cancel = false;
        INIT_WORK(&item->work, work_handler);

        mutex_lock(&list_lock);
        if (is_unloading) {
            mutex_unlock(&list_lock);
            kfree(item);
            return -EBUSY;
        }
        list_add_tail(&item->list, &work_list);
        mutex_unlock(&list_lock);

        queue_work(my_wq, &item->work);
        pr_info("Queued new work %d with %d stages\n", item->id, stages);
    }
    return count;
}

#if LINUX_VERSION_CODE >= KERNEL_VERSION(5, 6, 0)
static const struct proc_ops proc_ops = {
    .proc_open = proc_open,
    .proc_read = seq_read,
    .proc_write = proc_write,
    .proc_lseek = seq_lseek,
    .proc_release = single_release,
};
#else
static const struct file_operations proc_ops = {
    .open = proc_open,
    .read = seq_read,
    .write = proc_write,
    .llseek = seq_lseek,
    .release = single_release,
};
#endif

static int __init tsulab_init(void) {
    my_wq = alloc_workqueue("tsulab_wq", WQ_UNBOUND, 4);
    if (!my_wq) return -ENOMEM;

    proc_entry = proc_create("tsulab", 0666, NULL, &proc_ops);
    if (!proc_entry) {
        destroy_workqueue(my_wq);
        return -ENOMEM;
    }

    for (int i = 0; i < 3; i++) {
        struct my_work *item = kmalloc(sizeof(*item), GFP_KERNEL);
        if (!item) continue;

        item->id = ++work_counter;
        item->stages = (get_random_u32() % 4) + 2;
        item->current_stage = 0;
        item->cancel = false;
        INIT_WORK(&item->work, work_handler);

        mutex_lock(&list_lock);
        list_add_tail(&item->list, &work_list);
        mutex_unlock(&list_lock);

        queue_work(my_wq, &item->work);
    }

    pr_info("Module loaded\n");
    return 0;
}

static void __exit tsulab_exit(void) {
    struct my_work *item, *tmp;
    LIST_HEAD(local_list);
    proc_remove(proc_entry);
    mutex_lock(&list_lock);
    is_unloading = true;
    list_for_each_entry(item, &work_list, list) {
        item->cancel = true;
    }
    list_splice_init(&work_list, &local_list);
    mutex_unlock(&list_lock);

    list_for_each_entry_safe(item, tmp, &local_list, list) {
        cancel_work_sync(&item->work);
        pr_info("Work %d cleaned up\n", item->id);
        kfree(item);
    }

    destroy_workqueue(my_wq);
    pr_info("Module unloaded\n");
}

module_init(tsulab_init);
module_exit(tsulab_exit);
MODULE_LICENSE("GPL");
