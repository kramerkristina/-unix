#include <linux/bio.h>
#include <linux/blk-mq.h>
#include <linux/module.h>
#include <linux/sizes.h>

static struct blk_mq_tag_set tag_set;
static struct gendisk *disk;

static blk_status_t blkzero_queue_rq(struct blk_mq_hw_ctx *hctx,
                                    const struct blk_mq_queue_data *data)
{
    struct request *request = data->rq;
    struct bio *bio;

    if (req_op(request) != REQ_OP_READ)
        return BLK_STS_NOTSUPP;

    blk_mq_start_request(request);
    __rq_for_each_bio(bio, request)
        zero_fill_bio(bio);
    blk_mq_end_request(request, BLK_STS_OK);
    return BLK_STS_OK;
}

static const struct blk_mq_ops queue_ops = {
    .queue_rq = blkzero_queue_rq,
};

static const struct block_device_operations disk_ops = {
    .owner = THIS_MODULE,
};

static int __init blkzero_init(void)
{
    int ret;

    ret = blk_mq_alloc_sq_tag_set(&tag_set, &queue_ops, 16, 0);
    if (ret)
        return ret;

    disk = blk_mq_alloc_disk(&tag_set, NULL, NULL);
    if (IS_ERR(disk)) {
        ret = PTR_ERR(disk);
        goto free_tags;
    }

    disk->fops = &disk_ops;
    disk->flags |= GENHD_FL_NO_PART;
    strscpy(disk->disk_name, "blkzero");
    set_capacity(disk, SZ_1M / SECTOR_SIZE);
    set_disk_ro(disk, true);

    ret = add_disk(disk);
    if (!ret)
        return 0;

    put_disk(disk);
free_tags:
    blk_mq_free_tag_set(&tag_set);
    return ret;
}

static void __exit blkzero_exit(void)
{
    del_gendisk(disk);
    put_disk(disk);
    blk_mq_free_tag_set(&tag_set);
}

module_init(blkzero_init);
module_exit(blkzero_exit);

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Блочное устройство, возвращающее нули при чтении");
