#include <linux/module.h>
#include <linux/blkdev.h>
#include <linux/blk-mq.h>

#define DEV_NAME "myzero"      
#define DEV_SIZE (1024 * 1024)  

static int major_num;
static struct gendisk *disk;

static struct blk_mq_tag_set tag_set = {
    .nr_hw_queues = 1,
    .queue_depth  = 16,
    .numa_node    = NUMA_NO_NODE,
};

static blk_status_t myzero_queue_rq(struct blk_mq_hw_ctx *hctx,
                                    const struct blk_mq_queue_data *bd)
{
    struct request *rq = bd->rq;
    struct bio_vec bvec;
    struct req_iterator iter;

    if (req_op(rq) != REQ_OP_READ) {
        blk_mq_end_request(rq, BLK_STS_IOERR);
        return BLK_STS_IOERR;
    }

    blk_mq_start_request(rq);

    rq_for_each_segment(bvec, rq, iter) {
        void *kaddr = kmap_local_page(bvec.bv_page);
        memset(kaddr + bvec.bv_offset, 0, bvec.bv_len);
        kunmap_local(kaddr);
    }

    blk_mq_end_request(rq, BLK_STS_OK);
    return BLK_STS_OK;
}

static const struct blk_mq_ops myzero_mq_ops = {
    .queue_rq = myzero_queue_rq,
};

static const struct block_device_operations myzero_fops = {
    .owner = THIS_MODULE,
};

static int __init myzero_init(void)
{
    int ret;

    major_num = register_blkdev(0, DEV_NAME);
    if (major_num < 0)
        return major_num;

    tag_set.ops = &myzero_mq_ops;

    ret = blk_mq_alloc_tag_set(&tag_set);
    if (ret)
        goto err_unregister;

    disk = blk_mq_alloc_disk(&tag_set, NULL, NULL);
    if (IS_ERR(disk)) {
        ret = PTR_ERR(disk);
        goto err_tag_set;
    }

    disk->major       = major_num;
    disk->first_minor = 0;
    disk->minors      = 1;
    disk->fops        = &myzero_fops;
    strscpy(disk->disk_name, DEV_NAME, DISK_NAME_LEN);
    set_capacity(disk, DEV_SIZE / 512);

    ret = add_disk(disk);
    if (ret)
        goto err_disk;

    printk(KERN_INFO "myzero: loaded, major=%d\n", major_num); 
    return 0;

err_disk:
    put_disk(disk);
err_tag_set:
    blk_mq_free_tag_set(&tag_set);
err_unregister:
    unregister_blkdev(major_num, DEV_NAME);
    return ret;
}

static void __exit myzero_exit(void)
{
    del_gendisk(disk);
    put_disk(disk);
    blk_mq_free_tag_set(&tag_set);
    unregister_blkdev(major_num, DEV_NAME);
    printk(KERN_INFO "myzero: unloaded\n");
}

module_init(myzero_init);
module_exit(myzero_exit);
MODULE_LICENSE("GPL");
