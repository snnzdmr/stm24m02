# ST M24M02 EEPROM Driver with Intelligent Power Management (Zephyr RTOS)

This project implements a custom driver for the **ST M24M02 I2C EEPROM** on **Zephyr RTOS**, focusing on safe, efficient, and automated power management. The design leverages Zephyr’s **Regulator API** and **Runtime Power Management (PM)** to handle shared power rails and ultra‑low‑power operation.

---

## 📌 Overview

The EEPROM is powered through a regulator shared with multiple peripherals. This means:

* The power rail cannot be toggled arbitrarily.
* The regulator must turn off **only after all devices using it are idle**.
* Power-up timing must be respected to avoid read/write failures.

To address these challenges, this driver integrates:

* **regulator-fixed** for shared power rail management
* **startup-delay-us** and **off-on-delay-us** timing configuration
* **Runtime PM** to wake/suspend the device automatically during I/O operations

This provides a robust and OS-driven approach to power management.

---

## ⚙️ Features

* Full read/write EEPROM functionality
* Automatic power-up and stabilization before operations
* Safe regulator shutdown based on reference counting
* Runtime PM: device resumes only when needed
* No manual GPIO handling required
* Ideal for ultra-low-power embedded systems

---

## 🧩 How It Works

### **1. Regulator Management**

The shared power rail is defined in the device tree using `regulator-fixed`:

* Ensures the regulator stays active while any device is busy
* Applies power sequencing delays

### **2. Runtime Power Management**

The driver calls:

* `pm_device_resume()` before I/O
* `pm_device_suspend()` after I/O

Zephyr handles the rest, making power usage seamless and automatic.

---

## 📁 Directory Structure

```
project/
├─ drivers/
│  └─ eeprom/
│     └─ m24m02.c
├─ boards/
├─ src/
├─ CMakeLists.txt
└─ README.md
```

---

## 📜 Device Tree Example

```dts
reg_3v3_sw: regulator-3v3-sw {
    compatible = "regulator-fixed";
    regulator-name = "vcc_3v3_sw";
    enable-gpios = <&gpioc 7 GPIO_ACTIVE_HIGH>;
    startup-delay-us = <20000>;   // 20 ms stabilization
    off-on-delay-us = <5000>;     // 5 ms spacing
};
```

---

## 🚀 Usage

Simply perform EEPROM read/write operations:

```c
uint8_t buffer[16];

// Read
eeprom_read(dev, 0x0000, buffer, sizeof(buffer));

// Write
eeprom_write(dev, 0x0010, buffer, sizeof(buffer));
```

Runtime PM and the regulator system ensure safe, automatic power control.

---

## 🧠 Why This Matters

Managing shared power rails manually is:

* Error-prone
* Hard to scale
* Vulnerable to race conditions

Using Zephyr’s infrastructure allows:

* Predictable behavior
* Automatic sequencing
* Lower energy consumption
* Cleaner driver code

---

## 📌 Summary

This project demonstrates how Zephyr’s **Regulator API** and **Runtime PM** can be combined to build intelligent, low-power drivers for embedded devices—without any manual power toggling.

More peripherals will be integrated using the same architecture in future updates.

---

## 📧 Contact

For questions or contributions, feel free to reach out!
