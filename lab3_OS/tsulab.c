#include <linux/init.h>
#include <linux/module.h>
#include <linux/proc_fs.h>
#include <linux/seq_file.h>
#include <linux/timekeeping.h>

static struct proc_dir_entry *session_entry;

static int session_show(struct seq_file *output, void *unused)
{
    /* Сессия начнётся 11 января 2027 года в полночь по местному времени (10 января в 17:00 по UTC). */
    const time64_t session_start = mktime64(2027, 1, 10, 17, 0, 0);
    time64_t remaining = session_start - ktime_get_real_seconds();

    seq_printf(output, "Seconds until session: %lld\n",
               remaining > 0 ? (long long)remaining : 0LL);
    return 0;
}

static int __init session_init(void)
{
    session_entry = proc_create_single("tsulab", 0444, NULL, session_show);
    if (!session_entry)
        return -ENOMEM;

    pr_info("Welcome to the Tomsk State University\n");
    return 0;
}

static void __exit session_exit(void)
{
    proc_remove(session_entry);
    pr_info("Tomsk State University forever!\n");
}

module_init(session_init);
module_exit(session_exit);
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("TSU session countdown");
