#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/interrupt.h>
#include <linux/fs.h>
#include <linux/delay.h>			//用于演示睡眠/延迟

#define DEMO_IRQ_NUM 1				//仅作演示用的中断号（实际开发中应使用硬件申请的 irq或GPIO转换的irq）

static int irq_number = DEMO_IRQ_NUM;
static int my_dev_id;

/**
 * 1. 硬中断处理函数（Top Half）
 * 特点：运行在硬中断上下文中，绝对不能睡眠。
 * 职责：快速确认硬件状态，并通知内核启动对应的线程。
 */
static irqreturn_t demo_hard_irq_handler(int irq, void *dev_id) {
	printk(KERN_INFO "Hard IRQ handler called for IRQ %d\n", irq);
	//可以在这里读取硬件寄存器判断是否是本设备的物理中断
	//如果不是，返回 IRQ_NONE；如果是，返回 IRQ_WAKE_THREAD 唤醒下半部线程

	return IRQ_WAKE_THREAD;
}

/**
 * 2. 线程化处理函数（Bottom Half / Thread Handler）
 * 特点：运行在进程上下文（内核线程）中。
 * 职责：处理耗时逻辑、与硬件交互、允许睡眠和阻塞。
 */
static irqreturn_t demo_thread_fn(int irq, void *dev_id) {
	printk(KERN_INFO "Threaded IRQ handler called for IRQ %d\n", irq);
	//这里可以执行耗时操作、与硬件交互，甚至睡眠
	msleep(100); // 模拟耗时操作
	printk(KERN_INFO "Threaded IRQ handler finished for IRQ %d\n", irq);
	return IRQ_HANDLED;
}

static int __init demo_init(void) {
	int ret;
	pr_info("Demo IRQ Module Loading...\n");
	/*
	 * 参数详解：
	 * 1. irq_number: 中断号
	 * 2. demo_hard_irq_handler: 硬中断函数 (Top Half)
	 * 3. demo_thread_fn: 线程化中断函数 (Bottom Half)
	 * 4. IRQF_SHARED | IRQF_TRIGGER_FALLING: 中断标志（共享中断、下降沿触发等）
	 * 5. "demo_irq_device": 设备的名称（可在 /proc/interrupts 中看到）
	 * 6. dev_id: 传递给中断函数的设备私有数据指针（这里传 NULL）
	 */
	ret = request_threaded_irq(irq_number,
							   demo_hard_irq_handler,
							   demo_thread_fn,
							   IRQF_SHARED | IRQF_TRIGGER_FALLING,
							   "demo_irq_device",
							   &my_dev_id);
	if (ret) {
		pr_err("Demo IRQ: Failed to request threaded irq, error %d\n", ret);
		return ret;
	}

	pr_info("Demo IRQ Module Loaded and requested IRQ %d successfully.\n", irq_number);
	return 0;
}

static void __exit demo_exit(void) {
	// 释放中断，同时会安全地销毁对应的内核线程
	free_irq(irq_number, &my_dev_id);
	pr_info("Demo IRQ Module Unloaded.\n");
}

module_init(demo_init);
module_exit(demo_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("derek sunder");
MODULE_DESCRIPTION("request_irq demo");
