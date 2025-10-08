#include <iostream>
#include <gpiod.h>
#include <unistd.h>
#include <string>
#include <cstring>
#include <termios.h>
#include <poll.h>

// GPIO pin definitions for relays
const int RELAY1_PIN = 23;  // GPIO 23 (Physical pin 16)
const int RELAY2_PIN = 24;  // GPIO 24 (Physical pin 18)

const char* GPIO_CHIP = "gpiochip0";
const char* CONSUMER_NAME = "relay_controller";

class RelayController {
private:
    struct gpiod_chip *chip_;
    struct gpiod_line *relay1_, *relay2_;
    bool relay1_state_;
    bool relay2_state_;
    struct termios original_settings_;

public:
    RelayController() : relay1_state_(false), relay2_state_(false) {
        // Open GPIO chip
        chip_ = gpiod_chip_open_by_name(GPIO_CHIP);
        if (!chip_) {
            throw std::runtime_error("Could not open GPIO chip");
        }

        // Get GPIO lines for relays
        relay1_ = gpiod_chip_get_line(chip_, RELAY1_PIN);
        relay2_ = gpiod_chip_get_line(chip_, RELAY2_PIN);
        
        if (!relay1_ || !relay2_) {
            throw std::runtime_error("Could not get GPIO lines");
        }

        // Request output mode for both relays, start with OFF (0)
        if (gpiod_line_request_output(relay1_, CONSUMER_NAME, 0) < 0 ||
            gpiod_line_request_output(relay2_, CONSUMER_NAME, 0) < 0) {
            throw std::runtime_error("Could not request GPIO lines as output");
        }

        // Save terminal settings for keyboard input
        tcgetattr(STDIN_FILENO, &original_settings_);

        std::cout << "Relay controller initialized!" << std::endl;
        std::cout << "Relay 1: GPIO " << RELAY1_PIN << " (Physical pin 16)" << std::endl;
        std::cout << "Relay 2: GPIO " << RELAY2_PIN << " (Physical pin 18)" << std::endl;
    }

    ~RelayController() {
        // Turn off relays and cleanup
        if (relay1_) {
            gpiod_line_set_value(relay1_, 0);
            gpiod_line_release(relay1_);
        }
        if (relay2_) {
            gpiod_line_set_value(relay2_, 0);
            gpiod_line_release(relay2_);
        }
        if (chip_) {
            gpiod_chip_close(chip_);
        }
        
        // Restore terminal settings
        tcsetattr(STDIN_FILENO, TCSANOW, &original_settings_);
        
        std::cout << "Relays turned OFF and cleanup complete." << std::endl;
    }

    void setRelay1(bool state) {
        relay1_state_ = state;
        gpiod_line_set_value(relay1_, state ? 1 : 0);
        std::cout << "Relay 1: " << (state ? "ON" : "OFF") << std::endl;
    }

    void setRelay2(bool state) {
        relay2_state_ = state;
        gpiod_line_set_value(relay2_, state ? 1 : 0);
        std::cout << "Relay 2: " << (state ? "ON" : "OFF") << std::endl;
    }

    void setBothRelays(bool state) {
        setRelay1(state);
        setRelay2(state);
    }

    void toggleRelay1() {
        setRelay1(!relay1_state_);
    }

    void toggleRelay2() {
        setRelay2(!relay2_state_);
    }

    void reverseRelays() {
        bool temp_relay1 = relay1_state_;
        setRelay1(relay2_state_);
        setRelay2(temp_relay1);
        std::cout << "Relays reversed!" << std::endl;
    }

    void getStatus() {
        std::cout << "Status - Relay 1: " << (relay1_state_ ? "ON" : "OFF") 
                  << ", Relay 2: " << (relay2_state_ ? "ON" : "OFF") << std::endl;
    }

    // Non-blocking keyboard input
    char getKey() {
        struct termios new_settings = original_settings_;
        new_settings.c_lflag &= ~(ICANON | ECHO);
        tcsetattr(STDIN_FILENO, TCSANOW, &new_settings);
        
        struct pollfd pfd = {STDIN_FILENO, POLLIN, 0};
        if (poll(&pfd, 1, 10) > 0) {
            char c = 0;
            read(STDIN_FILENO, &c, 1);
            tcsetattr(STDIN_FILENO, TCSANOW, &original_settings_);
            return c;
        }
        tcsetattr(STDIN_FILENO, TCSANOW, &original_settings_);
        return 0;
    }

    void printInstructions() {
        std::cout << "\n=============================" << std::endl;
        std::cout << "Relay Keyboard Control" << std::endl;
        std::cout << "=============================" << std::endl;
        std::cout << "a : Turn Relay 1 ON, Relay 2 OFF" << std::endl;
        std::cout << "s : Turn Relay 1 OFF, Relay 2 ON" << std::endl;
        std::cout << "r : Reverse relay states" << std::endl;
        std::cout << "o : Turn both relays ON" << std::endl;
        std::cout << "f : Turn both relays OFF" << std::endl;
        std::cout << "t : Show status" << std::endl;
        std::cout << "q : Quit" << std::endl;
        std::cout << "=============================" << std::endl;
        std::cout << "Press Ctrl+C to quit\n" << std::endl;
    }

    void keyboardControl() {
        printInstructions();
        getStatus();

        char key;
        while (true) {
            key = getKey();
            
            if (key == 'a') {
                // Relay 1 ON, Relay 2 OFF
                setRelay1(true);
                setRelay2(false);
            } else if (key == 's') {
                // Relay 1 OFF, Relay 2 ON  
                setRelay1(false);
                setRelay2(true);
            } else if (key == 'r') {
                // Reverse relay states
                reverseRelays();
            } else if (key == 'o') {
                // Both ON
                setBothRelays(true);
            } else if (key == 'f') {
                // Both OFF
                setBothRelays(false);
            } else if (key == 't') {
                // Show status
                getStatus();
            } else if (key == 'q' || key == '\x03') {
                // Quit (q key or Ctrl+C)
                break;
            }
            
            // Small delay to prevent excessive CPU usage
            usleep(50000); // 50ms
        }
    }
};

void printUsage() {
    std::cout << "\n=== Relay Controller ===" << std::endl;
    std::cout << "Usage: ./relay_controller <command>" << std::endl;
    std::cout << "\nCommands:" << std::endl;
    std::cout << "  keyboard - Keyboard control mode (RECOMMENDED)" << std::endl;
    std::cout << "  1on      - Turn Relay 1 ON" << std::endl;
    std::cout << "  1off     - Turn Relay 1 OFF" << std::endl;
    std::cout << "  2on      - Turn Relay 2 ON" << std::endl;
    std::cout << "  2off     - Turn Relay 2 OFF" << std::endl;
    std::cout << "  allon    - Turn both relays ON" << std::endl;
    std::cout << "  alloff   - Turn both relays OFF" << std::endl;
    std::cout << "  reverse  - Reverse relay states" << std::endl;
    std::cout << "  status   - Show relay status" << std::endl;
    std::cout << "  test     - Run test sequence" << std::endl;
    std::cout << "\nFor interactive control:" << std::endl;
    std::cout << "  ./relay_controller keyboard" << std::endl;
}

void runTest(RelayController& controller) {
    std::cout << "\n=== Running Relay Test Sequence ===" << std::endl;
    
    controller.getStatus();
    sleep(1);
    
    std::cout << "Testing Relay 1..." << std::endl;
    controller.setRelay1(true);
    sleep(2);
    controller.setRelay1(false);
    sleep(1);
    
    std::cout << "Testing Relay 2..." << std::endl;
    controller.setRelay2(true);
    sleep(2);
    controller.setRelay2(false);
    sleep(1);
    
    std::cout << "Testing both relays..." << std::endl;
    controller.setBothRelays(true);
    sleep(2);
    controller.setBothRelays(false);
    
    std::cout << "Test sequence complete!" << std::endl;
    controller.getStatus();
}

void interactiveMode(RelayController& controller) {
    std::cout << "\n=== Interactive Relay Control ===" << std::endl;
    std::cout << "Commands: 1, 2, both, off, status, quit" << std::endl;
    
    std::string input;
    while (true) {
        std::cout << "\nrelay> ";
        std::getline(std::cin, input);
        
        if (input == "quit" || input == "q" || input == "exit") {
            break;
        } else if (input == "1") {
            controller.toggleRelay1();
        } else if (input == "2") {
            controller.toggleRelay2();
        } else if (input == "both") {
            controller.setBothRelays(true);
        } else if (input == "off") {
            controller.setBothRelays(false);
        } else if (input == "status") {
            controller.getStatus();
        } else if (input == "help") {
            std::cout << "1 - toggle relay 1, 2 - toggle relay 2" << std::endl;
            std::cout << "both - turn both on, off - turn both off" << std::endl;
            std::cout << "status - show status, quit - exit" << std::endl;
        } else {
            std::cout << "Unknown command. Type 'help' for commands." << std::endl;
        }
    }
}

int main(int argc, char* argv[]) {
    try {
        RelayController controller;

        if (argc < 2) {
            printUsage();
            return 1;
        }

        std::string command = argv[1];

        if (command == "keyboard") {
            controller.keyboardControl();
        } else if (command == "1on") {
            controller.setRelay1(true);
        } else if (command == "1off") {
            controller.setRelay1(false);
        } else if (command == "2on") {
            controller.setRelay2(true);
        } else if (command == "2off") {
            controller.setRelay2(false);
        } else if (command == "allon") {
            controller.setBothRelays(true);
        } else if (command == "alloff") {
            controller.setBothRelays(false);
        } else if (command == "reverse") {
            controller.reverseRelays();
        } else if (command == "status") {
            controller.getStatus();
        } else if (command == "test") {
            runTest(controller);
        } else {
            std::cout << "Unknown command: " << command << std::endl;
            printUsage();
            return 1;
        }

    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        std::cerr << "Make sure to run with proper GPIO permissions!" << std::endl;
        std::cerr << "Try: sudo chmod 666 /dev/gpiochip*" << std::endl;
        return 1;
    }

    return 0;
}
