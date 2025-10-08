# Linear Actuator Controller (C++ ROS2)

A ROS2 C++ node for controlling linear actuators using GPIO and PWM on Raspberry Pi hardware.

## Overview

This project provides keyboard-controlled linear actuator functionality using:
- **GPIO pins** for direction control (LIN1, LIN2, EN)
- **PWM signals** for  High side drivgin and speed control (HIN1, HIN2) 
- **libgpiod** library for modern GPIO access
- **Non-blocking keyboard input** for real-time control

## Hardware Requirements

- Raspberry Pi (tested on Pi 5)
- Linear actuator with motor driver
- GPIO connections as defined in the code:
  - `HIN1_PIN = 19` (PWM3 - requires PWM setup)
  - `HIN2_PIN = 13` (PWM1 - requires PWM setup)
  - `LIN1_PIN = 1` (GPIO)
  - `LIN2_PIN = 0` (GPIO)
  - `EN_PIN = 22` (GPIO)

## PWM Pin Mapping on Raspberry Pi 5

The following GPIO pins support PWM functionality:

| GPIO Pin | PWM Channel | Physical Pin | PWM sysfs Path | Alt Function |
|----------|-------------|--------------|----------------|--------------|
| **GPIO 12** | PWM0_CHAN0 | Pin 32 | `/sys/class/pwm/pwmchip0/pwm0` | a0 |
| **GPIO 13** | PWM0_CHAN1 | Pin 33 | `/sys/class/pwm/pwmchip0/pwm1` | a0 |
| **GPIO 14** | PWM0_CHAN2 | Pin 8 | `/sys/class/pwm/pwmchip0/pwm2` | a0 |
| **GPIO 15** | PWM0_CHAN3 | Pin 10 | `/sys/class/pwm/pwmchip0/pwm3` | a0 |
| **GPIO 18** | PWM0_CHAN2 | Pin 12 | `/sys/class/pwm/pwmchip0/pwm2` | a0 |
| **GPIO 19** | PWM0_CHAN3 | Pin 35 | `/sys/class/pwm/pwmchip0/pwm3` | a0 |

**Note:** Multiple GPIO pins can share the same PWM channel. Only 4 independent PWM signals are possible (CHAN0-CHAN3).

## Complete PWM Setup Guide (Raspberry Pi 5)

This section provides a comprehensive guide based on real-world testing to set up PWM channels on Raspberry Pi 5.

### Understanding PWM on Raspberry Pi 5

**Key Concepts:**
- **Hardware PWM** is controlled by the PWM subsystem (`/sys/class/pwm/`)
- **GPIO pins** must be configured to PWM alternate function before they can output PWM
- **4 PWM channels** are available: `pwm0`, `pwm1`, `pwm2`, `pwm3`
- **Multiple GPIO pins** can map to the same PWM channel (only one can be active at a time)

### Critical Discovery: GPIO vs PWM Control

❌ **Common Mistake:** Using `gpioset` commands on PWM pins
```bash
# This WON'T work for PWM output:
sudo gpioset gpiochip0 19=1  # This is GPIO control, not PWM
```

✅ **Correct Approach:** Configure pin function first, then use PWM subsystem
```bash
# 1. Set GPIO pin to PWM function
sudo pinctrl set 19 a3  # Set to PWM alternate function

# 2. Use PWM subsystem to control the signal
echo 1 > /sys/class/pwm/pwmchip0/pwm3/enable
```

### Step-by-Step PWM Setup Process

#### Step 1: Verify PWM Hardware Availability
```bash
# Check if PWM chip is available (should show pwmchip0)
ls -la /sys/class/pwm/

# Check number of available PWM channels (should show 4)
cat /sys/class/pwm/pwmchip0/npwm

# Find PWM-capable GPIO pins
for i in {0..27}; do 
    echo -n "GPIO$i: "; 
    sudo pinctrl funcs $i | grep -o "PWM[^,]*" || echo "No PWM"; 
done
```

#### Step 2: Configure GPIO Pin Functions for PWM

**CRITICAL:** GPIO pins must be set to correct alternate function for PWM output.

##### For GPIO 19 (PWM0_CHAN3):
```bash
# Check current pin function
sudo pinctrl get 19
# Output: 19: op dh pd | hi // GPIO19 = output (default)

# Set to PWM function (discovered through testing: alt function 3)
sudo pinctrl set 19 a3

# Verify PWM function is active
sudo pinctrl get 19
# Should show: 19: a3 pd | lo // GPIO19 = PWM0_CHAN3
```

##### For GPIO 13 (PWM0_CHAN1):
```bash
# Check current function
sudo pinctrl get 13

# Set to PWM function
sudo pinctrl set 13 a0  # Alt function 0 for GPIO 13

# Verify
sudo pinctrl get 13
# Should show: 13: a0 ... // GPIO13 = PWM0_CHAN1
```

##### For GPIO 12 (PWM0_CHAN0):
```bash
# Check current function (often UART by default)
sudo pinctrl get 12
# Often shows: 12: a2 pn | hi // GPIO12 = TXD4

# Set to PWM function
sudo pinctrl set 12 a0

# Verify
sudo pinctrl get 12
# Should show: 12: a0 pn | lo // GPIO12 = PWM0_CHAN0
```

#### Step 3: Export and Configure PWM Channels
```bash
# Set PWM subsystem permissions
sudo chmod 666 /sys/class/pwm/pwmchip0/export
sudo chmod 666 /sys/class/pwm/pwmchip0/unexport

# Export PWM channel 3 (for GPIO 19)
echo 3 > /sys/class/pwm/pwmchip0/export

# Export PWM channel 1 (for GPIO 13)  
echo 1 > /sys/class/pwm/pwmchip0/export

# Set permissions for PWM channel files
sudo chmod 666 /sys/class/pwm/pwmchip0/pwm3/*
sudo chmod 666 /sys/class/pwm/pwmchip0/pwm1/*

# Verify channels are available
ls -la /sys/class/pwm/pwmchip0/
# Should show pwm1/ and pwm3/ directories
```

#### Step 4: Test PWM Output Manually

##### Test GPIO 19 (PWM Channel 3):
```bash
# Set period (500Hz = 2,000,000 nanoseconds)
echo 2000000 > /sys/class/pwm/pwmchip0/pwm3/period

# Set duty cycle (90% = 1,800,000 ns)
echo 1800000 > /sys/class/pwm/pwmchip0/pwm3/duty_cycle

# Enable PWM output
echo 1 > /sys/class/pwm/pwmchip0/pwm3/enable

# GPIO 19 should now output 90% PWM at 500Hz!
# Use oscilloscope to verify: 0V-3.3V square wave, 90% duty cycle
```

##### Test Different Duty Cycles:
```bash
# 50% duty cycle
echo 1000000 > /sys/class/pwm/pwmchip0/pwm3/duty_cycle

# 10% duty cycle  
echo 200000 > /sys/class/pwm/pwmchip0/pwm3/duty_cycle

# Disable PWM
echo 0 > /sys/class/pwm/pwmchip0/pwm3/enable
```

### Troubleshooting Common Issues

#### Issue 1: "No such file or directory" when accessing PWM files
**Cause:** PWM channel not exported or pin not configured for PWM
**Solution:**
```bash
# Check if channel is exported
ls -la /sys/class/pwm/pwmchip0/
# Export if missing
echo 3 > /sys/class/pwm/pwmchip0/export
```

#### Issue 2: PWM channel exported but no signal on GPIO pin
**Cause:** GPIO pin not configured to PWM alternate function
**Solution:**
```bash
# Check pin function
sudo pinctrl get 19
# If not showing PWM function, set it:
sudo pinctrl set 19 a3
```

#### Issue 3: "Device or resource busy" when exporting
**Cause:** PWM channel already exported
**Solution:**
```bash
# Check if already exported
ls -la /sys/class/pwm/pwmchip0/pwm3/
# If exists, just proceed with configuration
```

#### Issue 4: Permission denied accessing PWM files
**Solution:**
```bash
sudo chmod 666 /sys/class/pwm/pwmchip0/export
sudo chmod 666 /sys/class/pwm/pwmchip0/pwm*/*
```

### PWM Channel to GPIO Pin Mapping (Verified on Pi 5)

| PWM Channel | Primary GPIO | Alt GPIO | Alt Function | Physical Pin |
|-------------|--------------|----------|--------------|--------------|
| `pwm0` | GPIO 12 | GPIO 18 | a0 | 32, 12 |
| `pwm1` | GPIO 13 | - | a0 | 33 |
| `pwm2` | GPIO 14 | GPIO 18 | a0 | 8, 12 |
| `pwm3` | GPIO 15 | GPIO 19 | a0, a3 | 10, 35 |

**Note:** GPIO 19 requires `a3` (alt function 3) for PWM, while others use `a0`.

## Building and Installation

### 1. Build the Package

```bash
cd ~/ros2_ws
colcon build --packages-select cpp_gpio_actuator
source install/setup.bash
```

### 2. Install Dependencies

Ensure you have the required libraries:
```bash
sudo apt update
sudo apt install libgpiod-dev
```

## Running the Node

### Quick Start (if permissions are already set up)

```bash
cd ~/ros2_ws
source install/setup.bash
ros2 run cpp_gpio_actuator actuator_controller_cpp
```

## GPIO and PWM Permission Setup

### ⚠️ Common Issue: Permission Denied Errors

If you encounter errors like:
- `Could not open GPIO chip`
- `Failed to open PWM export file`
- `Failed to open PWM property file`

Follow these steps to fix permissions:

### Step 1: Fix GPIO Permissions

```bash
# Check current GPIO device permissions
ls -la /dev/gpiochip*

# Fix GPIO permissions (allows user access)
sudo chmod 666 /dev/gpiochip*

# Verify permissions are set (should show rw-rw-rw-)
ls -la /dev/gpiochip*
```

### Step 2: Enable PWM (Raspberry Pi)

#### For Raspberry Pi 5:
```bash
# Add PWM overlay to boot config
echo "dtoverlay=pwm" | sudo tee -a /boot/firmware/config.txt

# Reboot to apply device tree changes
sudo reboot
```

#### For older Raspberry Pi models:
```bash
# Add PWM overlay to boot config
echo "dtoverlay=pwm" | sudo tee -a /boot/config.txt

# Reboot to apply device tree changes
sudo reboot
```

### Step 3: Configure GPIO Pins for PWM Function

**IMPORTANT:** GPIO pins must be set to PWM alternate function before they can output PWM signals.

#### Set GPIO 19 to PWM function (PWM0_CHAN3):
```bash
# Check current function of GPIO 19
sudo pinctrl get 19

# Set GPIO 19 to PWM function (alt function 0)
sudo pinctrl set 19 a0

# Verify it's set correctly
sudo pinctrl get 19
# Should show: 19: a0 ... // GPIO19 = PWM0_CHAN3
```

#### Set GPIO 13 to PWM function (PWM0_CHAN1):
```bash
# Check current function of GPIO 13
sudo pinctrl get 13

# Set GPIO 13 to PWM function (alt function 0)  
sudo pinctrl set 13 a0

# Verify it's set correctly
sudo pinctrl get 13
# Should show: 13: a0 ... // GPIO13 = PWM0_CHAN1
```

#### Available PWM Functions by Pin:
```bash
# Check all PWM-capable pins and their functions
for i in 12 13 14 15 18 19; do 
    echo -n "GPIO$i: "; sudo pinctrl funcs $i | grep -o "PWM[^,]*"; 
done
```

### Step 4: Set PWM Permissions (After Reboot)

```bash
# Check if PWM chip is available
ls -la /sys/class/pwm/

# Fix PWM export/unexport permissions
sudo chmod 666 /sys/class/pwm/pwmchip0/export
sudo chmod 666 /sys/class/pwm/pwmchip0/unexport

# Export PWM channels (0 and 1)
echo 0 > /sys/class/pwm/pwmchip0/export
echo 1 > /sys/class/pwm/pwmchip0/export

# Set permissions for PWM channel files
sudo chmod 666 /sys/class/pwm/pwmchip0/pwm*/*

# Verify PWM channels are available
ls -la /sys/class/pwm/pwmchip0/
```

### Step 4: Create Permanent Permission Setup (Optional)

To avoid manually setting permissions after each reboot, create a udev rule:

```bash
# Create udev rule file
sudo nano /etc/udev/rules.d/99-gpio-pwm.rules
```

Add the following content:
```
# GPIO permissions
SUBSYSTEM=="gpio", KERNEL=="gpiochip*", MODE="0666"

# PWM permissions
SUBSYSTEM=="pwm", KERNEL=="pwmchip*", MODE="0666"
ACTION=="add", SUBSYSTEM=="pwm", KERNEL=="pwm*", RUN+="/bin/chmod 666 /sys/class/pwm/%k/*"
```

Then reload udev rules:
```bash
sudo udevadm control --reload-rules
sudo udevadm trigger
```

## Complete Setup Script

For convenience, here's a complete setup script:

```bash
#!/bin/bash
# setup_permissions.sh

echo "Setting up GPIO and PWM permissions..."

# Step 1: GPIO permissions
echo "Setting GPIO permissions..."
sudo chmod 666 /dev/gpiochip*

# Step 2: PWM permissions
echo "Setting PWM permissions..."
if [ -d "/sys/class/pwm/pwmchip0" ]; then
    sudo chmod 666 /sys/class/pwm/pwmchip0/export 2>/dev/null || true
    sudo chmod 666 /sys/class/pwm/pwmchip0/unexport 2>/dev/null || true
    
    # Export PWM channels if not already exported
    echo 0 > /sys/class/pwm/pwmchip0/export 2>/dev/null || true
    echo 1 > /sys/class/pwm/pwmchip0/export 2>/dev/null || true
    
    # Set PWM channel permissions
    sudo chmod 666 /sys/class/pwm/pwmchip0/pwm*/* 2>/dev/null || true
    
    echo "PWM setup complete."
else
    echo "PWM chip not found. Make sure PWM overlay is enabled and reboot."
fi

echo "Permission setup complete!"
```

Save this as `setup_permissions.sh`, make it executable, and run it:
```bash
chmod +x setup_permissions.sh
./setup_permissions.sh
```

## Automatic PWM Setup on Boot (Systemd Service)

For a **fully automated solution** that handles PWM setup on every boot, use the included systemd service setup.

### Creating the Automatic PWM Service

The repository includes `setup_pwm_service.sh` which creates a systemd service for automatic PWM configuration:

```bash
# Run the service setup script (one-time setup)
cd ~/ros2_ws/src/cpp_gpio_actuator
chmod +x setup_pwm_service.sh
./setup_pwm_service.sh
```

### What the Service Does

The systemd service automatically:
1. ✅ **Waits for PWM hardware** to be available
2. ✅ **Exports PWM channels** 0 and 1 (and others as needed)
3. ✅ **Sets proper permissions** on all PWM channel files
4. ✅ **Runs on every boot** automatically
5. ✅ **Logs status** to system journal

### Service Configuration Details

The service creates two files:

#### 1. Service Script (`/usr/local/bin/setup-actuator-pwm.sh`):
```bash
#!/bin/bash
# Wait for PWM chip to be available
sleep 2

# Export PWM channels if they don't exist
if [ ! -d "/sys/class/pwm/pwmchip0/pwm0" ]; then
    echo 0 > /sys/class/pwm/pwmchip0/export 2>/dev/null || true
fi

if [ ! -d "/sys/class/pwm/pwmchip0/pwm1" ]; then
    echo 1 > /sys/class/pwm/pwmchip0/export 2>/dev/null || true
fi

if [ ! -d "/sys/class/pwm/pwmchip0/pwm3" ]; then
    echo 3 > /sys/class/pwm/pwmchip0/export 2>/dev/null || true
fi

# Set permissions for PWM channel files
chmod 666 /sys/class/pwm/pwmchip0/pwm*/period 2>/dev/null || true
chmod 666 /sys/class/pwm/pwmchip0/pwm*/duty_cycle 2>/dev/null || true
chmod 666 /sys/class/pwm/pwmchip0/pwm*/enable 2>/dev/null || true
chmod 666 /sys/class/pwm/pwmchip0/pwm*/polarity 2>/dev/null || true

echo "PWM setup completed at $(date)"
```

#### 2. Systemd Service File (`/etc/systemd/system/actuator-pwm-setup.service`):
```ini
[Unit]
Description=Setup PWM permissions for actuator controller
After=multi-user.target
Wants=multi-user.target

[Service]
Type=oneshot
ExecStart=/usr/local/bin/setup-actuator-pwm.sh
RemainAfterExit=yes
StandardOutput=journal
StandardError=journal

[Install]
WantedBy=multi-user.target
```

### Managing the Service

#### Check Service Status:
```bash
sudo systemctl status actuator-pwm-setup.service
```

#### View Service Logs:
```bash
sudo journalctl -u actuator-pwm-setup.service
```

#### Manually Run Service:
```bash
sudo systemctl start actuator-pwm-setup.service
```

#### Disable Service (if needed):
```bash
sudo systemctl disable actuator-pwm-setup.service
```

### Complete Automated Setup

With **both udev rules AND systemd service** installed:

1. **GPIO permissions** → Handled by udev rules
2. **PWM export** → Handled by systemd service  
3. **PWM permissions** → Handled by systemd service
4. **Pin function setup** → Still needs manual configuration (one-time)

#### One-Time Pin Configuration:
```bash
# Set GPIO pins to PWM function (survives reboot)
sudo pinctrl set 19 a3  # GPIO 19 -> PWM0_CHAN3
sudo pinctrl set 13 a0  # GPIO 13 -> PWM0_CHAN1
```

#### After Complete Setup:
```bash
# Just reboot and run your node - everything should work!
sudo reboot

# After reboot:
cd ~/ros2_ws
source install/setup.bash
ros2 run cpp_gpio_actuator actuator_controller_cpp
# Should work immediately! 🎉
```

## Integrating PWM with ROS2 Node

### Prerequisites for Node Operation
Before running the ROS2 actuator node, ensure:

1. **PWM overlay is enabled** (in `/boot/firmware/config.txt`)
2. **GPIO pins are configured for PWM function**
3. **PWM channels are exported and permissions set**
4. **GPIO permissions are set**

### Complete Setup for Node Operation

#### Quick Setup Script for Node:
```bash
#!/bin/bash
# complete_pwm_setup.sh - Run before starting ROS2 node

echo "Setting up PWM for ROS2 actuator node..."

# 1. Set GPIO permissions
sudo chmod 666 /dev/gpiochip*

# 2. Configure GPIO pins for PWM function
echo "Configuring GPIO pins for PWM..."
sudo pinctrl set 19 a3  # GPIO 19 -> PWM0_CHAN3
sudo pinctrl set 13 a0  # GPIO 13 -> PWM0_CHAN1

# 3. Set PWM permissions
sudo chmod 666 /sys/class/pwm/pwmchip0/export
sudo chmod 666 /sys/class/pwm/pwmchip0/unexport

# 4. Export required PWM channels
echo "Exporting PWM channels..."
echo 3 > /sys/class/pwm/pwmchip0/export 2>/dev/null || echo "PWM channel 3 already exported"
echo 1 > /sys/class/pwm/pwmchip0/export 2>/dev/null || echo "PWM channel 1 already exported"

# 5. Set PWM channel permissions
sudo chmod 666 /sys/class/pwm/pwmchip0/pwm3/* 2>/dev/null || true
sudo chmod 666 /sys/class/pwm/pwmchip0/pwm1/* 2>/dev/null || true

# 6. Verify setup
echo "Verifying setup..."
echo "GPIO 19 function: $(sudo pinctrl get 19)"
echo "GPIO 13 function: $(sudo pinctrl get 13)"
echo "Available PWM channels: $(ls /sys/class/pwm/pwmchip0/pwm*/ 2>/dev/null | grep -o 'pwm[0-9]' | sort)"

echo "Setup complete! You can now run the ROS2 node."
```

#### Running the Node:
```bash
# 1. Run setup script
chmod +x complete_pwm_setup.sh
./complete_pwm_setup.sh

# 2. Build and run node
cd ~/ros2_ws
colcon build --packages-select cpp_gpio_actuator
source install/setup.bash
ros2 run cpp_gpio_actuator actuator_controller_cpp
```

### Expected Node Output:
When successful, you should see:
```
[INFO] [timestamp] [actuator_controller_cpp]: TESTING MODE: Applying 90% PWM to GPIO pin 19 (PWM channel 3)
[INFO] [timestamp] [actuator_controller_cpp]: Driver is ENABLED - PWM active on pin 19, Complementary PWM on pin 1.
[INFO] [timestamp] [actuator_controller_cpp]: Press Ctrl+C to stop.
```

### Verifying PWM Output:
With the node running, check PWM output:
```bash
# In another terminal, verify PWM is active
cat /sys/class/pwm/pwmchip0/pwm3/enable  # Should show 1
cat /sys/class/pwm/pwmchip0/pwm3/period  # Should show 2000000 (500Hz)
cat /sys/class/pwm/pwmchip0/pwm3/duty_cycle  # Should show 1800000 (90%)

# Use oscilloscope on GPIO 19 (Physical pin 35) to see:
# - 500Hz square wave
# - 90% duty cycle  
# - 0V to 3.3V amplitude
```

### Node Code Mapping:
The ROS2 node uses this PWM mapping:
```cpp
const int HIN1_PIN = 19; // PWM (pwm3 on Pi 5) - GPIO 19 = PWM0_CHAN3
const int HIN2_PIN = 13; // PWM (pwm1 on Pi 5) - GPIO 13 = PWM0_CHAN1

// PWM Setup in code:
hin1_pwm_ = std::make_unique<PwmPin>(0, 3);  // PWM chip 0, channel 3 -> GPIO 19
hin2_pwm_ = std::make_unique<PwmPin>(0, 1);  // PWM chip 0, channel 1 -> GPIO 13
```

### Troubleshooting Node Issues:

#### Node fails with "Could not open GPIO chip":
```bash
sudo chmod 666 /dev/gpiochip*
```

#### Node fails with "Failed to open PWM export file":
```bash
sudo chmod 666 /sys/class/pwm/pwmchip0/export
```

#### Node fails with "Failed to open PWM property file":
```bash
# Export the channel and set permissions
echo 3 > /sys/class/pwm/pwmchip0/export
sudo chmod 666 /sys/class/pwm/pwmchip0/pwm3/*
```

#### No PWM signal on oscilloscope:
```bash
# Check GPIO pin function
sudo pinctrl get 19
# Should show: 19: a3 pd | lo // GPIO19 = PWM0_CHAN3

# If not, set it:
sudo pinctrl set 19 a3
```

## Usage

### Keyboard Controls

Once the node is running successfully, you'll see:

```
---------------------------
Linear Actuator Keyboard Control (C++ / libgpiod)
---------------------------
w : Extend
x : Retract
s : Toggle Driver Enable
---------------------------
Press Ctrl+C to quit
```

### Control Keys:
- **`w`** - Extend the actuator (forward motion)
- **`x`** - Retract the actuator (backward motion)
- **`s`** - Toggle driver enable/disable (also applies brake)
- **`Ctrl+C`** - Quit the program safely

### Status Messages:
- `Driver is ENABLED` - Motor can be controlled
- `Driver is DISABLED` - Motor is disabled
- `Extending...` - Actuator moving forward
- `Retracting...` - Actuator moving backward
- `Braking motor.` - Motor stopped and braked

## Troubleshooting

### Problem: "Could not open GPIO chip"
**Solution:** Run the GPIO permission fix:
```bash
sudo chmod 666 /dev/gpiochip*
```

### Problem: "Failed to open PWM export file"
**Solution:** Check if PWM is enabled and fix permissions:
```bash
# Check if PWM overlay is in boot config
grep "dtoverlay=pwm" /boot/firmware/config.txt

# If not found, add it and reboot
echo "dtoverlay=pwm" | sudo tee -a /boot/firmware/config.txt
sudo reboot
```

### Problem: "Failed to open PWM property file"
**Solution:** Export PWM channels and fix permissions:
```bash
echo 0 > /sys/class/pwm/pwmchip0/export
echo 1 > /sys/class/pwm/pwmchip0/export
sudo chmod 666 /sys/class/pwm/pwmchip0/pwm*/*
```

### Problem: "Device or resource busy" when exporting PWM
**Solution:** PWM channel is already exported or in use. Check:
```bash
ls -la /sys/class/pwm/pwmchip0/
# If pwm0 and pwm1 directories exist, just fix permissions:
sudo chmod 666 /sys/class/pwm/pwmchip0/pwm*/*
```

### Problem: Node works but no physical response
**Check:**
1. Verify hardware connections, pin definitions in code
2. Check power supply
3. Verify motor driver is properly connected and powered
4. Test individual GPIO/PWM signals with a multimeter

## Technical Details

### Non-blocking Keyboard Input
The code uses non-blocking keyboard input to allow:
- Real-time response to key presses
- Continuous ROS2 node operation
- 100ms control loop timing
- Proper cleanup on exit

This is implemented using:
- `termios` for terminal settings
- `poll()` for non-blocking input checking
- Custom `get_key()` function with 10ms timeout

### GPIO Control Method
Uses modern `libgpiod` library instead of deprecated sysfs GPIO:
- More reliable and faster
- Better resource management
- Proper kernel integration
- Thread-safe operations

### PWM Control Method
Uses sysfs PWM interface for PWM control:
- Standard Linux PWM subsystem
- Configurable frequency and duty cycle
- Hardware PWM for precise timing
- Automatic cleanup on exit

## Code Structure

- **`PwmPin` class**: Manages PWM channels via sysfs
- **`ActuatorController` class**: Main ROS2 node with GPIO and PWM control
- **`get_key()`**: Non-blocking keyboard input handler
- **`control_loop()`**: 100ms timer-based control logic

## Configuration

Modify these constants in the code to match your hardware:

```cpp
const int HIN1_PIN = 19; // PWM pin 1
const int HIN2_PIN = 13; // PWM pin 0  
const int LIN1_PIN = 1;  // GPIO pin 1
const int LIN2_PIN = 0;  // GPIO pin 0
const int EN_PIN = 22;   // Enable pin

const int PWM_FREQ = 500;        // PWM frequency in Hz
const double MOVE_SPEED = 0.9;   // Motor speed (0.0 to 1.0)
```

## Safety Notes

- Always test with low speeds first (`MOVE_SPEED = 0.1`)
- Ensure proper electrical isolation
- voltage levels must match your hardware
- Use appropriate current limiting
- Test Estop functionality (`s` key)
- Never leave running unattended

