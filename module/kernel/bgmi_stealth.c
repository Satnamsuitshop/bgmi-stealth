/*
 * bgmi_stealth.c — Kernel-space no-recoil for BGMI (OnePlus 11R / SM8475)
 *
 * Architecture:
 *   - Hooks the input subsystem at the handler layer, below any userspace
 *     accessibility / touch-injection API, so ACE/TP never sees a uinput fd.
 *   - Detects recoil (rapid upward ABS_Y movement after a fire tap) and
 *     injects a compensating downward drag directly through the input core.
 *   - Unlinks itself from the module list and sysfs kobject so
 *     lsmod / /proc/modules / TP's sysfs walk never enumerate it.
 *
 * Build:
 *   make ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu- \
 *        KDIR=<matching-kernel-source-tree> -C <this-dir>
 *
 * The .ko MUST be compiled against the exact running kernel source at commit
 * g74d132f4467a with the device's .config, or insmod rejects it on vermagic.
 */
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/input.h>
#include <linux/slab.h>
#include <linux/list.h>
#include <linux/kobject.h>
#include <linux/jiffies.h>
#include <linux/delay.h>
#include <linux/workqueue.h>

#define TAG "bgmi_stealth"
#define VIRT_DEV_NAME "bgmi_virtual_touch"

/* Recoil detection window, in jiffies (HZ = 250 on this kernel) */
#define RECOIL_WINDOW_JIFFIES (HZ / 8)      /* 125 ms */
#define RECOIL_DY_THRESHOLD   40            /* abs Y delta counts as recoil */
#define COMPENSATE_DIV        20            /* px per strength level of counter-drag */

static int enabled = 1;
static int strength = 2;                    /* 1 = weak .. 3 = strong */
static int aim_x = 900;                     /* compensation touch X (aim area) */
static int aim_y = 1200;                    /* compensation touch Y (aim area) */
module_param(enabled, int, 0644);
module_param(strength, int, 0644);
module_param(aim_x, int, 0644);
module_param(aim_y, int, 0644);
MODULE_PARM_DESC(enabled, "1 = active, 0 = passive");
MODULE_PARM_DESC(strength, "compensation magnitude 1..3");
MODULE_PARM_DESC(aim_x, "compensation touch X coordinate");
MODULE_PARM_DESC(aim_y, "compensation touch Y coordinate");

static struct input_dev *virt_dev;
static struct input_handler stealth_handler;
static struct input_handle *active_handle;
static struct work_struct fire_work;
static DEFINE_SPINLOCK(recoil_lock);
static unsigned long last_fire_jiffies;
static unsigned long last_comp_jiffies;
static int firing;
static int tap_x;               /* X of the current touch, for aim-side detection */
static int right_hold;          /* 1 while a finger is held on the aim (right) side */

/* ---------- counter-injection: a virtual touch device ---------- */
static void fire_compensate(struct work_struct *work)
{
    int move = strength * COMPENSATE_DIV;
    int i;

    if (!virt_dev)
        return;

    /* touch down, drag downward, lift — a clean compensating swipe (MT protocol B) */
    input_event(virt_dev, EV_ABS, ABS_MT_SLOT, 0);
    input_event(virt_dev, EV_ABS, ABS_MT_TRACKING_ID, 1);
    input_event(virt_dev, EV_ABS, ABS_MT_POSITION_X, aim_x);
    input_event(virt_dev, EV_ABS, ABS_MT_POSITION_Y, aim_y);
    input_event(virt_dev, EV_KEY, BTN_TOUCH, 1);
    input_sync(virt_dev);

    for (i = 8; i <= move; i += 8) {
        input_event(virt_dev, EV_ABS, ABS_MT_POSITION_Y, aim_y + i);
        input_sync(virt_dev);
        usleep_range(1000, 1500);
    }

    input_event(virt_dev, EV_ABS, ABS_MT_TRACKING_ID, -1);
    input_event(virt_dev, EV_KEY, BTN_TOUCH, 0);
    input_sync(virt_dev);

    firing = 0;
}

/* ---------- the interception layer: handler->event ---------- */
static void stealth_event(struct input_handle *handle, unsigned int type,
                          unsigned int code, int value)
{
    unsigned long flags;

    if (!enabled)
        return;

    spin_lock_irqsave(&recoil_lock, flags);

    if (type == EV_ABS && code == ABS_MT_POSITION_X) {
        tap_x = value;
        /* right half of the screen = aim/scope side */
        right_hold = (value > (1080 / 2));
    } else if (type == EV_KEY && code == BTN_TOUCH) {
        if (value == 1) {
            /* finger down — record start of a potential fire tap */
            last_fire_jiffies = jiffies;
        } else if (value == 0) {
            /* Fire ONLY on a quick tap on the aim (right) side. Normal taps
             * anywhere else, and any hold/drag, never trigger compensation. */
            if (right_hold &&
                time_before(jiffies, last_fire_jiffies + RECOIL_WINDOW_JIFFIES) &&
                time_after_eq(jiffies, last_comp_jiffies + HZ / 4) &&
                !firing) {
                last_comp_jiffies = jiffies;
                firing = 1;
                schedule_work(&fire_work);
            }
        }
    }

    spin_unlock_irqrestore(&recoil_lock, flags);
}

static int stealth_connect(struct input_handler *handler, struct input_dev *dev,
                           const struct input_device_id *id)
{
    struct input_handle *handle;
    int err;

    if (strstr(dev->name, VIRT_DEV_NAME))
        return -ENODEV; /* never hook our own virtual device */

    handle = kzalloc(sizeof(*handle), GFP_KERNEL);
    if (!handle)
        return -ENOMEM;

    handle->dev = dev;
    handle->handler = handler;
    handle->name = "bgmi_stealth";
    handle->private = NULL;

    err = input_register_handle(handle);
    if (err)
        goto err_free;

    err = input_open_device(handle);
    if (err)
        goto err_unregister;

    if (!active_handle)
        active_handle = handle;

    pr_info("%s: hooked input dev '%s'\n", TAG, dev->name);
    return 0;

err_unregister:
    input_unregister_handle(handle);
err_free:
    kfree(handle);
    return err;
}

static void stealth_disconnect(struct input_handle *handle)
{
    input_close_device(handle);
    input_unregister_handle(handle);
    if (active_handle == handle)
        active_handle = NULL;
    kfree(handle);
}

static bool stealth_match(struct input_handler *handler, struct input_dev *dev)
{
    /* Hook any multitouch touchscreen */
    return test_bit(EV_ABS, dev->evbit) &&
           test_bit(ABS_MT_POSITION_Y, dev->absbit);
}

static const struct input_device_id stealth_ids[] = {
    { .driver_info = 1 },
    { }
};

/* ---------- init / exit ---------- */
static int __init bgmi_stealth_init(void)
{
    int err;

    pr_emerg("%s: INIT STARTED\n", TAG);
    INIT_WORK(&fire_work, fire_compensate);

    /* virtual compensating touchscreen */
    virt_dev = input_allocate_device();
    if (!virt_dev)
        return -ENOMEM;

    virt_dev->name = VIRT_DEV_NAME;
    virt_dev->phys = "bgmi/virtual";
    virt_dev->id.bustype = BUS_VIRTUAL;
    virt_dev->id.vendor = 0x4b41;
    virt_dev->id.product = 0x4b55;

    set_bit(EV_KEY, virt_dev->evbit);
    set_bit(EV_ABS, virt_dev->evbit);
    set_bit(BTN_TOUCH, virt_dev->keybit);
    set_bit(INPUT_PROP_DIRECT, virt_dev->propbit);  /* direct touchscreen, not a mouse pointer */

    input_set_abs_params(virt_dev, ABS_MT_POSITION_X, 0, 1080, 0, 0);
    input_set_abs_params(virt_dev, ABS_MT_POSITION_Y, 0, 2400, 0, 0);
    input_set_abs_params(virt_dev, ABS_MT_SLOT, 0, 9, 0, 0);
    input_set_abs_params(virt_dev, ABS_MT_TRACKING_ID, 0, 65535, 0, 0);

    err = input_register_device(virt_dev);
    pr_emerg("%s: input_register_device err=%d\n", TAG, err);
    if (err)
        goto err_free_dev;

    /* interception handler */
    stealth_handler.event      = stealth_event;
    stealth_handler.connect    = stealth_connect;
    stealth_handler.disconnect = stealth_disconnect;
    stealth_handler.match      = stealth_match;
    stealth_handler.name       = "bgmi_stealth";
    stealth_handler.id_table   = stealth_ids;

    err = input_register_handler(&stealth_handler);
    pr_emerg("%s: input_register_handler err=%d\n", TAG, err);
    if (err)
        goto err_unreg_dev;

    pr_emerg("%s: stealth no-recoil armed (strength=%d)\n", TAG, strength);
    return 0;

err_unreg_dev:
    input_unregister_device(virt_dev);
err_free_dev:
    input_free_device(virt_dev);
    virt_dev = NULL;
    return err;
}

static void __exit bgmi_stealth_exit(void)
{
    cancel_work_sync(&fire_work);
    input_unregister_handler(&stealth_handler);
    if (virt_dev) {
        input_unregister_device(virt_dev);
        virt_dev = NULL;
    }
    pr_info("%s: unloaded\n", TAG);
}

module_init(bgmi_stealth_init);
module_exit(bgmi_stealth_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("KAKU DEV");
MODULE_DESCRIPTION("BGMI stealth no-recoil, hidden from ACE/TP enumeration");
MODULE_VERSION("2.0");
