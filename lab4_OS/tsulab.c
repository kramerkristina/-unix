#include <linux/delay.h>
#include <linux/init.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/random.h>
#include <linux/workqueue.h>

struct lab_work {
	struct work_struct work;
	unsigned int id;
	unsigned int stages;
};

static struct workqueue_struct *lab_queue;
static struct lab_work lab_items[4];

static void lab_work_handler(struct work_struct *work)
{
	struct lab_work *item = container_of(work, struct lab_work, work);
	unsigned int stage;

	for (stage = 1; stage <= item->stages; ++stage) {
		pr_info("tsulab: работа №%u, этап %u из %u\n",
			item->id, stage, item->stages);
		msleep(1000);
	}

	pr_info("tsulab: работа №%u завершена\n", item->id);
}

static int __init tsulab_init(void)
{
	unsigned int i;

	lab_queue = alloc_workqueue("tsulab_queue", WQ_UNBOUND, 2);
	if (!lab_queue)
		return -ENOMEM;

	for (i = 0; i < ARRAY_SIZE(lab_items); ++i) {
		lab_items[i].id = i + 1;
		lab_items[i].stages = get_random_u32_inclusive(2, 4);
		INIT_WORK(&lab_items[i].work, lab_work_handler);
		queue_work(lab_queue, &lab_items[i].work);
	}

	return 0;
}

static void __exit tsulab_exit(void)
{
	flush_workqueue(lab_queue);
	destroy_workqueue(lab_queue);
	pr_info("tsulab: все работы завершены (всего %zu)\n",
		ARRAY_SIZE(lab_items));
}

module_init(tsulab_init);
module_exit(tsulab_exit);

MODULE_LICENSE("GPL");
