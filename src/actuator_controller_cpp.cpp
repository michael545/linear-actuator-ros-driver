#include <rclcpp/rclcpp.hpp>
#include <gpiod.h> // Use the C header

#include <iostream>
#include <fstream>
#include <string>
#include <stdexcept>
#include <chrono>
#include <thread>
#include <memory>
#include <cmath>  // For fmod function

// For non-blocking keyboard input
#include <unistd.h>
#include <termios.h>
#include <poll.h>

const int HIN1_PIN = 19; // PWM (pwm3 on Pi 5) - GPIO 19 = PWM0_CHAN3
const int HIN2_PIN = 13; // PWM (pwm1 on Pi 5) - GPIO 13 = PWM0_CHAN1
const int LIN1_PIN = 1;
const int LIN2_PIN = 0;
const int EN_PIN = 22;

const int PWM_FREQ = 500;
const double MOVE_SPEED = 0.9; // 0.0 to 1.0

const char* GPIO_CHIP = "gpiochip0";
const char* CONSUMER_NAME = "actuator_driver";

// Helper class to manage PWM via sysfs (This class does not need to change)
class PwmPin {
public:
    PwmPin(int pwm_chip, int pwm_channel) :
        chip_(pwm_chip), channel_(pwm_channel)
    {
        // Export the PWM channel if not already exported
        std::string export_path = "/sys/class/pwm/pwmchip" + std::to_string(chip_) + "/export";
        std::string channel_path = "/sys/class/pwm/pwmchip" + std::to_string(chip_) + "/pwm" + std::to_string(channel_);
        
        if (!std::ifstream(channel_path).good()) {
            std::ofstream export_file(export_path);
            if (!export_file.is_open()) {
                throw std::runtime_error("Failed to open PWM export file. Run as root?");
            }
            export_file << channel_;
            export_file.close();
            std::this_thread::sleep_for(std::chrono::milliseconds(300));
        }

        long period_ns = 1e9 / PWM_FREQ;
        set_value("period", period_ns);
        set_duty_cycle(0.0);
        set_value("enable", 1);
    }

    ~PwmPin() {
        set_duty_cycle(0.0);
        set_value("enable", 0);
    }

    void set_duty_cycle(double duty) {
        if (duty < 0.0) duty = 0.0;
        if (duty > 1.0) duty = 1.0;
        long period_ns = std::stol(read_value("period"));
        long duty_ns = static_cast<long>(period_ns * duty);
        set_value("duty_cycle", duty_ns);
    }

private:
    int chip_;
    int channel_;

    void set_value(const std::string& property, long value) {
        std::string path = "/sys/class/pwm/pwmchip" + std::to_string(chip_) + "/pwm" + std::to_string(channel_) + "/" + property;
        std::ofstream file(path);
        if (!file.is_open()) {
            throw std::runtime_error("Failed to open PWM property file: " + path);
        }
        file << value;
    }

    std::string read_value(const std::string& property) {
        std::string path = "/sys/class/pwm/pwmchip" + std::to_string(chip_) + "/pwm" + std::to_string(channel_) + "/" + property;
        std::ifstream file(path);
        if (!file.is_open()) {
            throw std::runtime_error("Failed to read PWM property file: " + path);
        }
        std::string value;
        file >> value;
        return value;
    }
};

class ActuatorController : public rclcpp::Node {
public:
    ActuatorController() : Node("actuator_controller_cpp") {
        // --- C-Style GPIO Setup ---
        chip_ = gpiod_chip_open_by_name(GPIO_CHIP);
        if (!chip_) { throw std::runtime_error("Could not open GPIO chip"); }

        lin1_ = gpiod_chip_get_line(chip_, LIN1_PIN);
        lin2_ = gpiod_chip_get_line(chip_, LIN2_PIN);
        en_pin_ = gpiod_chip_get_line(chip_, EN_PIN);
        if (!lin1_ || !lin2_ || !en_pin_) { throw std::runtime_error("Could not get GPIO lines"); }

        gpiod_line_request_output(lin1_, CONSUMER_NAME, 0);
        gpiod_line_request_output(lin2_, CONSUMER_NAME, 0);
        gpiod_line_request_output(en_pin_, CONSUMER_NAME, 1); // Enable starts ON

        // --- PWM Setup - PI 5 MAPPING ---
        hin1_pwm_ = std::make_unique<PwmPin>(0, 3);  // PWM chip 0, channel 3 -> GPIO 19
        hin2_pwm_ = std::make_unique<PwmPin>(0, 1);  // PWM chip 0, channel 1 -> GPIO 13
        
        // --- Keyboard Setup (COMMENTED OUT FOR TESTING) ---
        // tcgetattr(STDIN_FILENO, &original_settings_);
        
        // --- TESTING: Apply constant PWM to pin 19 (HIN1) with complementary signal on LIN1 ---
        RCLCPP_INFO(this->get_logger(), "TESTING MODE: Applying 90%% PWM to GPIO pin 19 (PWM channel 3)");
        RCLCPP_INFO(this->get_logger(), "TESTING MODE: Applying complementary 10%% PWM to GPIO pin 1 (LIN1)");
        hin2_pwm_->set_duty_cycle(0.0);  // Turn off HIN2 (pin 13)
        gpiod_line_set_value(lin2_, 1);  // LIN2 high (direction for extend)
        hin1_pwm_->set_duty_cycle(MOVE_SPEED);  // 90% PWM on pin 19 (PWM channel 3)
        
        // Start complementary PWM timer for LIN1
        complementary_pwm_timer_ = this->create_wall_timer(
            std::chrono::microseconds(100),  // 10kHz update rate for smoother PWM
            std::bind(&ActuatorController::complementary_pwm_loop, this));
        
        // --- Main Loop Timer (DISABLED FOR TESTING) ---
        // timer_ = this->create_wall_timer(
        //     std::chrono::milliseconds(100),
        //     std::bind(&ActuatorController::control_loop, this));
            
        // print_instructions();
        RCLCPP_INFO(this->get_logger(), "Driver is ENABLED - PWM active on pin 19, Complementary PWM on pin 1.");
        RCLCPP_INFO(this->get_logger(), "Press Ctrl+C to stop.");
    }

    ~ActuatorController() {
        RCLCPP_INFO(this->get_logger(), "Cleaning up GPIO...");
        hin1_pwm_->set_duty_cycle(0.0);
        hin2_pwm_->set_duty_cycle(0.0);
        
        // C-Style cleanup
        gpiod_line_set_value(lin1_, 0);
        gpiod_line_set_value(lin2_, 0);
        gpiod_line_set_value(en_pin_, 0);
        
        gpiod_line_release(lin1_);
        gpiod_line_release(lin2_);
        gpiod_line_release(en_pin_);
        gpiod_chip_close(chip_);
        
        // tcsetattr(STDIN_FILENO, TCSANOW, &original_settings_);  // COMMENTED OUT FOR TESTING
    }

private:
    // COMMENTED OUT FOR TESTING - NO KEYBOARD INPUT
    /*
    void control_loop() {
        char key = get_key();

        if (driver_enabled_) {
            if (key == 'w') { // Extend
                RCLCPP_INFO(this->get_logger(), "Extending...");
                hin2_pwm_->set_duty_cycle(0.0);
                gpiod_line_set_value(lin1_, 0);
                gpiod_line_set_value(lin2_, 1);
                hin1_pwm_->set_duty_cycle(MOVE_SPEED);
            } else if (key == 'x') { // Retract
                RCLCPP_INFO(this->get_logger(), "Retracting...");
                hin1_pwm_->set_duty_cycle(0.0);
                gpiod_line_set_value(lin2_, 0);
                gpiod_line_set_value(lin1_, 1);
                hin2_pwm_->set_duty_cycle(MOVE_SPEED);
            }
        }

        if (key == 's') { // Toggle Enable
            RCLCPP_INFO(this->get_logger(), "Braking motor.");
            hin1_pwm_->set_duty_cycle(0.0);
            hin2_pwm_->set_duty_cycle(0.0);
            gpiod_line_set_value(lin1_, 1);
            gpiod_line_set_value(lin2_, 1);

            driver_enabled_ = !driver_enabled_;
            gpiod_line_set_value(en_pin_, driver_enabled_ ? 1 : 0);
            RCLCPP_INFO(this->get_logger(), driver_enabled_ ? "Driver is ENABLED." : "Driver is DISABLED.");
        } else if (key == '\x03') { // Ctrl+C
            rclcpp::shutdown();
        }
    }
    
    char get_key() {
        termios new_settings = original_settings_;
        new_settings.c_lflag &= ~(ICANON | ECHO);
        tcsetattr(STDIN_FILENO, TCSANOW, &new_settings);
        pollfd pfd = {STDIN_FILENO, POLLIN, 0};
        if (poll(&pfd, 1, 10) > 0) {
            char c = 0;
            read(STDIN_FILENO, &c, 1);
            tcsetattr(STDIN_FILENO, TCSANOW, &original_settings_);
            return c;
        }
        tcsetattr(STDIN_FILENO, TCSANOW, &original_settings_);
        return 0;
    }

    void print_instructions() {
        std::cout << "\n---------------------------\n"
                  << "Linear Actuator Keyboard Control (C++ / libgpiod)\n"
                  << "---------------------------\n"
                  << "w : Extend\n"
                  << "x : Retract\n"
                  << "s : Toggle Driver Enable\n"
                  << "---------------------------\n"
                  << "Press Ctrl+C to quit\n"
                  << std::endl;
    }
    */

    // Complementary PWM function for LIN1
    void complementary_pwm_loop() {
        static auto start_time = std::chrono::steady_clock::now();
        static double complement_duty_cycle = 1.0 - MOVE_SPEED;  // 10% for complementary 90%
        
        auto now = std::chrono::steady_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::microseconds>(now - start_time);
        
        // PWM period: 2000 microseconds (500Hz)
        double period_us = 2000.0;
        double phase = fmod(elapsed.count(), period_us) / period_us;
        
        // Complementary PWM: when main PWM is HIGH (90%), LIN1 is LOW (10%)
        // So LIN1 is HIGH for the first 10% of the cycle, LOW for the remaining 90%
        bool lin1_state = (phase < complement_duty_cycle);
        gpiod_line_set_value(lin1_, lin1_state ? 1 : 0);
    }

    rclcpp::TimerBase::SharedPtr timer_;
    rclcpp::TimerBase::SharedPtr complementary_pwm_timer_;  // Timer for complementary PWM on LIN1
    // C-Style GPIO handles
    struct gpiod_chip *chip_;
    struct gpiod_line *lin1_, *lin2_, *en_pin_;
    std::unique_ptr<PwmPin> hin1_pwm_, hin2_pwm_;
    bool driver_enabled_ = true;
    // termios original_settings_;  // COMMENTED OUT FOR TESTING
};

int main(int argc, char** argv) {
    rclcpp::init(argc, argv);
    try {
        auto node = std::make_shared<ActuatorController>();
        rclcpp::spin(node);
    } catch (const std::exception& e) {
        RCLCPP_FATAL(rclcpp::get_logger("actuator_controller_cpp"), "Unhandled exception: %s", e.what());
    }
    rclcpp::shutdown();
    return 0;
}