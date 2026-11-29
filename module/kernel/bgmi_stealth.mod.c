#include <linux/module.h>
#define INCLUDE_VERMAGIC
#include <linux/build-salt.h>
#include <linux/vermagic.h>
#include <linux/compiler.h>

BUILD_SALT;

MODULE_INFO(vermagic, VERMAGIC_STRING);
MODULE_INFO(name, KBUILD_MODNAME);

__visible struct module __this_module
__section(".gnu.linkonce.this_module") = {
	.name = KBUILD_MODNAME,
	.init = init_module,
#ifdef CONFIG_MODULE_UNLOAD
	.exit = cleanup_module,
#endif
	.arch = MODULE_ARCH_INIT,
};

#ifdef CONFIG_RETPOLINE
MODULE_INFO(retpoline, "Y");
#endif

static const struct modversion_info ____versions[]
__used __section("__versions") = {
	{ 0x7c24b32d, "module_layout" },
	{ 0xd8339549, "param_ops_int" },
	{ 0x1edc8012, "input_close_device" },
	{ 0x37a0cba, "kfree" },
	{ 0xf5a2012a, "input_unregister_handle" },
	{ 0x2e513500, "input_open_device" },
	{ 0xc984ee62, "input_register_handle" },
	{ 0xb38391e9, "kmem_cache_alloc_trace" },
	{ 0x8900b200, "kmalloc_caches" },
	{ 0x1e6d26a8, "strstr" },
	{ 0xd35cce70, "_raw_spin_unlock_irqrestore" },
	{ 0x732ac580, "queue_work_on" },
	{ 0x2d3385d3, "system_wq" },
	{ 0x15ba50a6, "jiffies" },
	{ 0x34db050b, "_raw_spin_lock_irqsave" },
	{ 0x12a38747, "usleep_range" },
	{ 0x3b938c8d, "input_event" },
	{ 0xa467bfcc, "input_unregister_handler" },
	{ 0xd969d6f4, "cancel_work_sync" },
	{ 0xdf5b2f63, "input_unregister_device" },
	{ 0xac72b90e, "input_register_handler" },
	{ 0xd329e1c6, "input_free_device" },
	{ 0xff775d7a, "input_register_device" },
	{ 0x837ac1f4, "input_set_abs_params" },
	{ 0xec2fc692, "cpu_hwcap_keys" },
	{ 0x14b89635, "arm64_const_caps_ready" },
	{ 0xe3db3c44, "input_allocate_device" },
	{ 0xc5850110, "printk" },
};

MODULE_INFO(depends, "");


MODULE_INFO(srcversion, "5953FE0DCAE8E9848045CCE");
