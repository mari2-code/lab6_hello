#include <linux/init.h>
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/slab.h>
#include <linux/list.h>
#include <linux/ktime.h>
#include <linux/moduleparam.h>

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Student");
MODULE_DESCRIPTION("Lab6: BUG_ON + fake kmalloc failure");

static int count = 5;                     /* параметр: кількість Hello (1..10) */
module_param(count, int, 0444);
MODULE_PARM_DESC(count, "Number of Hello messages (1..10)");

static bool force_kmalloc_fail = false;   /* параметр: ламати kmalloc для останнього елемента */
module_param(force_kmalloc_fail, bool, 0444);
MODULE_PARM_DESC(force_kmalloc_fail,
                 "If true, emulate kmalloc()==NULL for the last list element");

/* Один елемент списку */
struct hello_record {
    ktime_t start_time;
    struct list_head list;
};

/* Голова списку */
static LIST_HEAD(hello_list);

/* Окрема функція додавання в список (для аналізу OOPS) */
__attribute__((__noinline__))
static void add_to_list(struct list_head *node)
{
    BUG_ON(!node);                 /* тут можемо отримати BUG/OOPS */
    list_add_tail(node, &hello_list);
}

/* Ініціалізація модуля */
static int __init hello_init(void)
{
    int i;

    pr_info("hello: init, count=%d, force_kmalloc_fail=%d\n",
            count, force_kmalloc_fail);

    /* I. BUG_ON для неправильного параметра */
    BUG_ON(count == 0 || count > 10);

    for (i = 0; i < count; ++i) {
        struct hello_record *rec;

        /* II. Штучна помилка kmalloc()==NULL для останнього елемента */
        if (force_kmalloc_fail && i == count - 1) {
            pr_info("hello: forcing kmalloc()==NULL at i=%d\n", i);
            rec = NULL;
        } else {
            rec = kmalloc(sizeof(*rec), GFP_KERNEL);
            if (!rec) {
                pr_err("hello: REAL kmalloc failed at i=%d\n", i);
                return -ENOMEM;
            }
        }

        /* СПЕЦІАЛЬНО не перевіряємо rec на NULL */
        add_to_list(&rec->list);

        if (!rec)
            break;  /* сюди не дійдемо — буде OOPS раніше */

        rec->start_time = ktime_get();
        pr_info("hello: Hello, world! (%d)\n", i);
    }

    return 0;
}

/* Завершення модуля: виводимо список і звільняємо пам'ять */
static void __exit hello_exit(void)
{
    struct hello_record *rec, *tmp;
    int i = 0;

    pr_info("hello: exit, dumping list\n");

    list_for_each_entry_safe(rec, tmp, &hello_list, list) {
        s64 ns = ktime_to_ns(rec->start_time);
        pr_info("hello: [%d] time=%lld ns\n", i, (long long)ns);
        list_del(&rec->list);
        kfree(rec);
        ++i;
    }

    pr_info("hello: exit done, freed %d elements\n", i);
}

module_init(hello_init);
module_exit(hello_exit);
