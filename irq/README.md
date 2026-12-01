# Linux 线程化中断（Threaded IRQ）驱动示例（Linux 6.10）

本示例展示了在现代 Linux 内核（Linux 6.10）中如何使用 **`request_threaded_irq`** 注册与管理硬件中断，通过将中断处理拆分为**上半部（Top Half）**与**线程化下半部（Bottom Half）**，实现安全、高效的异步硬件事件处理。(实际上比较难触发，需要硬件真正发生中断才行)

---

## 1. 核心机制与代码架构

在现代 Linux 驱动开发中，**线程化中断（Threaded IRQ）**是官方推荐的中断处理标准模式：

1. **上半部（Top Half - `demo_hard_irq_handler`）**：
   * **执行上下文**：硬中断上下文（Hard IRQ Context），**绝对禁止睡眠或阻塞**。
   * **核心职责**：在硬件触发中断信号的瞬间同步执行。快速确认硬件状态，随后返回 **`IRQ_WAKE_THREAD`** 唤醒下半部内核线程。

2. **下半部（Bottom Half - `demo_thread_fn`）**：
   * **执行上下文**：进程上下文（内核为该中断自动创建的专用内核线程）。
   * **核心职责**：在硬中断返回后异步执行。**完全允许睡眠（如 `msleep`）、阻塞、加互斥锁（`mutex`）以及访问慢速总线（I2C/SPI）**。

---

## 2. 编译与运行步骤

根据 `Makefile` 配置（目标模块为 `irq_demo.ko`），操作步骤如下：

1. **编译内核模块**：
   ```bash
   make
   ```

2. **加载模块**：
   ```bash
   sudo insmod irq_demo.ko
   ```

3. **实时监控内核日志输出**：
   ```bash
   dmesg -w
   ```
   *(模块加载成功会输出 `Demo IRQ Module Loaded and requested IRQ 1 successfully.`；当中断触发时，会依次打印硬中断与线程化下半部的执行日志)*

4. **查看系统中断注册状态**：
   ```bash
   cat /proc/interrupts | grep demo_irq_device
   ```

5. **卸载模块**：
   ```bash
   sudo rmmod irq_demo
   ```

6. **清理编译产物**：
   ```bash
   make clean
   ```

---

## 3. 关键参数与开发注意事项

### ① 共享中断 (`IRQF_SHARED`) 与 `dev_id` 的匹配
* 当注册中断的 flags 中包含 `IRQF_SHARED`（允许多个设备共享同一条中断线）时，最后一个参数 `dev_id` **绝对不能传入 `NULL`**，否则内核会直接返回 `-22` (`-EINVAL`) 导致注册失败。
* 本示例中传入了静态变量地址 `&my_dev_id` 作为唯一标识；在模块卸载调用 `free_irq(irq_number, &my_dev_id)` 时，也**必须传入完全相同的 `dev_id` 指针**，否则会导致释放失败或内核异常。

### ② 中断号获取与实际触发说明
* 本示例为了演示结构，默认宏定义了 `DEMO_IRQ_NUM 1`（下降沿触发 `IRQF_TRIGGER_FALLING`）。在通用 PC 或虚拟机上，IRQ 1 通常由系统原生键盘驱动独占，手动敲击键盘不会触发本模块的回调。
* **实际硬件开发建议**：在真实驱动中，切勿硬编码中断号，应通过设备树函数 `platform_get_irq()` 或 GPIO 转换函数 `gpio_to_irq()` 动态获取有效的中断号，再通过外部硬件信号（如拉低对应 GPIO 引脚电平）即可完整触发上下半部流程。