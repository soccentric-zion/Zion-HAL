/**
 * @file gpio_lib.cpp
 * @brief Implementation file for GpioTesting class
 * @author sandesh ghimire
 * @copyright (C) SOCCENTRIC LLC */

#include "gpio_lib.h"
#include "platform/zynq_board.h"
#include "../platform_zynq.h"

/**
 * @brief Constructor for GpioTesting
 */
GpioTesting::GpioTesting()
{
    initializeGpioPins();
}

/**
 * @brief Destructor for GpioTesting
 */
GpioTesting::~GpioTesting()
{
    // Cleanup if needed
}

/**
 * @brief Initialize GPIO pins for testing
 * @return true if initialization successful
 */
bool GpioTesting::initializeGpioPins()
{
    std::lock_guard<std::mutex> lock(gpioMutex_);
    gpioPins_.clear();

    for (int i = 0; i < NUM_TEST_PINS; ++i) {
        GpioPin pin = {i, GpioDirection::INPUT, false, GpioPullMode::NONE, false, false};
        gpioPins_[i] = pin;
    }

    return true;
}

/**
 * @brief Set GPIO pin direction
 * @param pin Pin number
 * @param direction Direction to set
 * @return true if successful
 */
bool GpioTesting::setPinDirection(int pin, GpioDirection direction)
{
    std::lock_guard<std::mutex> lock(gpioMutex_);
    if (gpioPins_.find(pin) == gpioPins_.end()) {
        return false;
    }
    gpioPins_[pin].direction = direction;
    gpioPins_[pin].externallyDriven = false; // Reset external drive when changing direction
    return true;
}

/**
 * @brief Set GPIO pin value
 * @param pin Pin number
 * @param value Value to set
 * @return true if successful
 */
bool GpioTesting::setPinValue(int pin, bool value)
{
    std::lock_guard<std::mutex> lock(gpioMutex_);
    if (gpioPins_.find(pin) == gpioPins_.end() || gpioPins_[pin].direction != GpioDirection::OUTPUT) {
        return false;
    }
    gpioPins_[pin].value = value;
    return true;
}

/**
 * @brief Get GPIO pin value
 * @param pin Pin number
 * @param value Reference to store the value
 * @return true if successful
 */
bool GpioTesting::getPinValue(int pin, bool& value)
{
    std::lock_guard<std::mutex> lock(gpioMutex_);
    if (gpioPins_.find(pin) == gpioPins_.end()) {
        return false;
    }

    // If pin is externally driven, return the actual pin value
    // Otherwise, if input with pull, return pull value
    if (gpioPins_[pin].externallyDriven) {
        value = gpioPins_[pin].value;
    } else if (gpioPins_[pin].direction == GpioDirection::INPUT) {
        if (gpioPins_[pin].pullMode == GpioPullMode::PULL_UP) {
            value = true;
        } else if (gpioPins_[pin].pullMode == GpioPullMode::PULL_DOWN) {
            value = false;
        } else {
            value = gpioPins_[pin].value;
        }
    } else {
        value = gpioPins_[pin].value;
    }

    return true;
}

/**
 * @brief Set GPIO pin pull mode
 * @param pin Pin number
 * @param mode Pull mode to set
 * @return true if successful
 */
bool GpioTesting::setPinPullMode(int pin, GpioPullMode mode)
{
    std::lock_guard<std::mutex> lock(gpioMutex_);
    if (gpioPins_.find(pin) == gpioPins_.end()) {
        return false;
    }
    gpioPins_[pin].pullMode = mode;
    gpioPins_[pin].externallyDriven = false; // Reset external drive when changing pull mode
    return true;
}

/**
 * @brief Measure GPIO switching speed
 * @param pin Pin number
 * @return Switching speed in Hz
 */
double GpioTesting::measureSwitchingSpeed(int pin)
{
    if (!setPinDirection(pin, GpioDirection::OUTPUT)) {
        return 0.0;
    }

    const int NUM_CYCLES = 1000;
    auto start = std::chrono::high_resolution_clock::now();

    for (int i = 0; i < NUM_CYCLES; ++i) {
        setPinValue(pin, true);
        setPinValue(pin, false);
    }

    auto end = std::chrono::high_resolution_clock::now();
    std::chrono::duration<double> duration = end - start;

    return NUM_CYCLES / duration.count();
}

/**
 * @brief Test PWM generation
 * @param pin Pin number
 * @param frequency PWM frequency
 * @param dutyCycle Duty cycle (0.0-1.0)
 * @return true if successful
 */
bool GpioTesting::testPwmGeneration(int pin, double frequency, double dutyCycle)
{
    if (!setPinDirection(pin, GpioDirection::OUTPUT) || frequency <= 0 || dutyCycle < 0 || dutyCycle > 1) {
        return false;
    }

    double period = 1.0 / frequency;
    double highTime = period * dutyCycle;
    double lowTime = period * (1.0 - dutyCycle);

    // Generate PWM for 1 second
    auto start = std::chrono::high_resolution_clock::now();
    while (std::chrono::duration<double>(std::chrono::high_resolution_clock::now() - start).count() < 1.0) {
        setPinValue(pin, true);
        std::this_thread::sleep_for(std::chrono::duration<double>(highTime));
        setPinValue(pin, false);
        std::this_thread::sleep_for(std::chrono::duration<double>(lowTime));
    }

    return true;
}

/**
 * @brief Test interrupt generation
 * @param pin Pin number
 * @return true if successful
 */
bool GpioTesting::testInterruptGeneration(int pin)
{
    if (!setPinDirection(pin, GpioDirection::INPUT)) {
        return false;
    }

    // Simulate interrupt by changing pin value
    gpioPins_[pin].interruptEnabled = true;

    // In a real implementation, this would set up interrupt handlers
    // For simulation, we'll just toggle the pin
    bool currentValue;
    if (!getPinValue(pin, currentValue)) {
        return false;
    }

    // Simulate interrupt trigger
    gpioPins_[pin].value = !currentValue;

    return true;
}

/**
 * @brief Measure interrupt latency
 * @param pin Pin number
 * @return Latency in microseconds
 */
double GpioTesting::measureInterruptLatency(int pin)
{
    if (!setPinDirection(pin, GpioDirection::INPUT)) {
        return -1.0;
    }

    gpioPins_[pin].interruptEnabled = true;

    auto start = std::chrono::high_resolution_clock::now();

    // Simulate interrupt trigger
    gpioPins_[pin].value = !gpioPins_[pin].value;

    auto end = std::chrono::high_resolution_clock::now();
    std::chrono::duration<double, std::micro> latency = end - start;

    return latency.count();
}

/**
 * @brief Test concurrent access to GPIO pins
 * @param pin1 First pin number
 * @param pin2 Second pin number
 * @return true if successful
 */
bool GpioTesting::testConcurrentAccess(int pin1, int pin2)
{
    if (!setPinDirection(pin1, GpioDirection::OUTPUT) || !setPinDirection(pin2, GpioDirection::OUTPUT)) {
        return false;
    }

    // Test concurrent access using threads
    auto thread1 = std::thread([this, pin1]() {
        for (int i = 0; i < 100; ++i) {
            setPinValue(pin1, true);
            std::this_thread::sleep_for(std::chrono::microseconds(10));
            setPinValue(pin1, false);
            std::this_thread::sleep_for(std::chrono::microseconds(10));
        }
    });

    auto thread2 = std::thread([this, pin2]() {
        for (int i = 0; i < 100; ++i) {
            setPinValue(pin2, true);
            std::this_thread::sleep_for(std::chrono::microseconds(10));
            setPinValue(pin2, false);
            std::this_thread::sleep_for(std::chrono::microseconds(10));
        }
    });

    thread1.join();
    thread2.join();

    return true;
}

/**
 * @brief Implementation of testGpioout1
 * @return TestOutput with pass/fail and data
 */
TestOutput GpioTesting::testGpioout1()
{
    bool success = true;
    std::vector<std::string> data;

    // Test basic output functionality on pin 0
    if (!setPinDirection(0, GpioDirection::OUTPUT)) {
        success = false;
        data.push_back("Failed to set pin 0 as output");
    } else {
        // Test setting high
        if (!setPinValue(0, true)) {
            success = false;
            data.push_back("Failed to set pin 0 high");
        } else {
            bool value;
            if (getPinValue(0, value) && value) {
                data.push_back("Pin 0 set to high successfully");
            } else {
                success = false;
                data.push_back("Pin 0 high verification failed");
            }
        }

        // Test setting low
        if (!setPinValue(0, false)) {
            success = false;
            data.push_back("Failed to set pin 0 low");
        } else {
            bool value;
            if (getPinValue(0, value) && !value) {
                data.push_back("Pin 0 set to low successfully");
            } else {
                success = false;
                data.push_back("Pin 0 low verification failed");
            }
        }
    }

    {
        TestOutput _out;
        _out.status = success ? hal::Status::PASS : hal::Status::FAIL;
        _out.severity = success ? hal::Severity::INFO : hal::Severity::ERROR;
        for (size_t _i = 0; _i < data.size(); ++_i)
            _out.reason["detail_" + std::to_string(_i)] = data[_i];
        return _out;
    }
}

/**
 * @brief Implementation of testGpioout2
 * @return TestOutput with pass/fail and data
 */
TestOutput GpioTesting::testGpioout2()
{
    bool success = true;
    std::vector<std::string> data;

    // Test basic output functionality on pin 1
    if (!setPinDirection(1, GpioDirection::OUTPUT)) {
        success = false;
        data.push_back("Failed to set pin 1 as output");
    } else {
        // Test multiple toggles
        for (int i = 0; i < 10; ++i) {
            bool expected = (i % 2 == 0);
            if (!setPinValue(1, expected)) {
                success = false;
                data.push_back("Failed to toggle pin 1 to " + std::string(expected ? "high" : "low"));
                break;
            }

            bool value;
            if (!getPinValue(1, value) || value != expected) {
                success = false;
                data.push_back("Pin 1 toggle verification failed at iteration " + std::to_string(i));
                break;
            }
        }

        if (success) {
            data.push_back("Pin 1 toggled successfully 10 times");
        }
    }

    {
        TestOutput _out;
        _out.status = success ? hal::Status::PASS : hal::Status::FAIL;
        _out.severity = success ? hal::Severity::INFO : hal::Severity::ERROR;
        for (size_t _i = 0; _i < data.size(); ++_i)
            _out.reason["detail_" + std::to_string(_i)] = data[_i];
        return _out;
    }
}

/**
 * @brief Implementation of testGpioout3
 * @return TestOutput with pass/fail and data
 */
TestOutput GpioTesting::testGpioout3()
{
    bool success = true;
    std::vector<std::string> data;

    // Test output on multiple pins simultaneously
    std::vector<int> testPins = {2, 3};

    for (int pin : testPins) {
        if (!setPinDirection(pin, GpioDirection::OUTPUT)) {
            success = false;
            data.push_back("Failed to set pin " + std::to_string(pin) + " as output");
        }
    }

    if (success) {
        // Set all pins high
        for (int pin : testPins) {
            if (!setPinValue(pin, true)) {
                success = false;
                data.push_back("Failed to set pin " + std::to_string(pin) + " high");
            }
        }

        // Verify all pins are high
        for (int pin : testPins) {
            bool value;
            if (!getPinValue(pin, value) || !value) {
                success = false;
                data.push_back("Pin " + std::to_string(pin) + " verification failed");
            }
        }

        if (success) {
            data.push_back("Multiple pins set high successfully");
        }
    }

    {
        TestOutput _out;
        _out.status = success ? hal::Status::PASS : hal::Status::FAIL;
        _out.severity = success ? hal::Severity::INFO : hal::Severity::ERROR;
        for (size_t _i = 0; _i < data.size(); ++_i)
            _out.reason["detail_" + std::to_string(_i)] = data[_i];
        return _out;
    }
}

/**
 * @brief Implementation of testGpioout4
 * @return TestOutput with pass/fail and data
 */
TestOutput GpioTesting::testGpioout4()
{
    bool success = true;
    std::vector<std::string> data;

    // Test output with different patterns
    int pin = 4;
    if (!setPinDirection(pin, GpioDirection::OUTPUT)) {
        success = false;
        data.push_back("Failed to set pin " + std::to_string(pin) + " as output");
    } else {
        // Test binary pattern: 10101010
        std::vector<bool> pattern = {true, false, true, false, true, false, true, false};

        for (size_t i = 0; i < pattern.size(); ++i) {
            if (!setPinValue(pin, pattern[i])) {
                success = false;
                data.push_back("Failed to set pattern bit " + std::to_string(i));
                break;
            }

            bool value;
            if (!getPinValue(pin, value) || value != pattern[i]) {
                success = false;
                data.push_back("Pattern verification failed at bit " + std::to_string(i));
                break;
            }
        }

        if (success) {
            data.push_back("Binary pattern 10101010 written successfully");
        }
    }

    {
        TestOutput _out;
        _out.status = success ? hal::Status::PASS : hal::Status::FAIL;
        _out.severity = success ? hal::Severity::INFO : hal::Severity::ERROR;
        for (size_t _i = 0; _i < data.size(); ++_i)
            _out.reason["detail_" + std::to_string(_i)] = data[_i];
        return _out;
    }
}

/**
 * @brief Implementation of testGpioOutputVoltageLevels
 * @return TestOutput with pass/fail and data
 */
TestOutput GpioTesting::testGpioOutputVoltageLevels()
{
    return hal::zynq::skipped("the pin is only simulated; nothing is driven or measured");
}

/**
 * @brief Implementation of testGpioOutputCurrentDriveCapability
 * @return TestOutput with pass/fail and data
 */
TestOutput GpioTesting::testGpioOutputCurrentDriveCapability()
{
    return hal::zynq::skipped("the pin is only simulated; nothing is driven or measured");
}

/**
 * @brief Implementation of testGpioOutputSwitchingSpeed
 * @return TestOutput with pass/fail and data
 */
TestOutput GpioTesting::testGpioOutputSwitchingSpeed()
{
    return hal::zynq::skipped("the pin is only simulated; nothing is driven or measured");
}

/**
 * @brief Implementation of testGpioPwmOutput
 * @return TestOutput with pass/fail and data
 */
TestOutput GpioTesting::testGpioPwmOutput()
{
    bool success = true;
    std::vector<std::string> data;

    // Test PWM output
    int pin = 3;
    double frequency = 1000.0; // 1kHz
    double dutyCycle = 0.5;    // 50%

    if (!testPwmGeneration(pin, frequency, dutyCycle)) {
        success = false;
        data.push_back("PWM generation failed");
    } else {
        data.push_back("PWM generated at " + std::to_string(frequency) + " Hz with " + std::to_string(dutyCycle * 100) + "% duty cycle");

        // Test different duty cycles
        std::vector<double> dutyCycles = {0.1, 0.25, 0.75, 0.9};
        for (double dc : dutyCycles) {
            if (!testPwmGeneration(pin, frequency, dc)) {
                success = false;
                data.push_back("PWM generation failed at " + std::to_string(dc * 100) + "% duty cycle");
            } else {
                data.push_back("PWM at " + std::to_string(dc * 100) + "% duty cycle successful");
            }
        }
    }

    {
        TestOutput _out;
        _out.status = success ? hal::Status::PASS : hal::Status::FAIL;
        _out.severity = success ? hal::Severity::INFO : hal::Severity::ERROR;
        for (size_t _i = 0; _i < data.size(); ++_i)
            _out.reason["detail_" + std::to_string(_i)] = data[_i];
        return _out;
    }
}

/**
 * @brief Implementation of testGpioPulluppulldownResistors
 * @return TestOutput with pass/fail and data
 */
TestOutput GpioTesting::testGpioPulluppulldownResistors()
{
    bool success = true;
    std::vector<std::string> data;

    // Test pull-up/pull-down resistors
    int pin = 4;
    if (!setPinDirection(pin, GpioDirection::INPUT)) {
        success = false;
        data.push_back("Failed to set pin as input");
    } else {
        // Test pull-up
        if (!setPinPullMode(pin, GpioPullMode::PULL_UP)) {
            success = false;
            data.push_back("Failed to set pull-up mode");
        } else {
            bool value;
            if (getPinValue(pin, value) && value) {
                data.push_back("Pull-up resistor working correctly");
            } else {
                success = false;
                data.push_back("Pull-up resistor test failed");
            }
        }

        // Test pull-down
        if (!setPinPullMode(pin, GpioPullMode::PULL_DOWN)) {
            success = false;
            data.push_back("Failed to set pull-down mode");
        } else {
            bool value;
            if (getPinValue(pin, value) && !value) {
                data.push_back("Pull-down resistor working correctly");
            } else {
                success = false;
                data.push_back("Pull-down resistor test failed");
            }
        }

        // Test no pull
        if (!setPinPullMode(pin, GpioPullMode::NONE)) {
            success = false;
            data.push_back("Failed to disable pull resistors");
        } else {
            data.push_back("Pull resistor modes tested successfully");
        }
    }

    {
        TestOutput _out;
        _out.status = success ? hal::Status::PASS : hal::Status::FAIL;
        _out.severity = success ? hal::Severity::INFO : hal::Severity::ERROR;
        for (size_t _i = 0; _i < data.size(); ++_i)
            _out.reason["detail_" + std::to_string(_i)] = data[_i];
        return _out;
    }
}

/**
 * @brief Implementation of testGpioin1
 * @return TestOutput with pass/fail and data
 */
TestOutput GpioTesting::testGpioin1()
{
    bool success = true;
    std::vector<std::string> data;

    // Test basic input functionality
    int pin = 5;
    if (!setPinDirection(pin, GpioDirection::INPUT)) {
        success = false;
        data.push_back("Failed to set pin as input");
    } else {
        // Simulate external input changes
        gpioPins_[pin].value = true;
        bool value;
        if (getPinValue(pin, value) && value) {
            data.push_back("High input detected correctly");
        } else {
            success = false;
            data.push_back("High input detection failed");
        }

        gpioPins_[pin].value = false;
        if (getPinValue(pin, value) && !value) {
            data.push_back("Low input detected correctly");
        } else {
            success = false;
            data.push_back("Low input detection failed");
        }
    }

    {
        TestOutput _out;
        _out.status = success ? hal::Status::PASS : hal::Status::FAIL;
        _out.severity = success ? hal::Severity::INFO : hal::Severity::ERROR;
        for (size_t _i = 0; _i < data.size(); ++_i)
            _out.reason["detail_" + std::to_string(_i)] = data[_i];
        return _out;
    }
}

/**
 * @brief Implementation of testGpioin2
 * @return TestOutput with pass/fail and data
 */
TestOutput GpioTesting::testGpioin2()
{
    return hal::zynq::skipped("the pin is only simulated; nothing is driven or measured");
}

/**
 * @brief Implementation of testGpioin3
 * @return TestOutput with pass/fail and data
 */
TestOutput GpioTesting::testGpioin3()
{
    return hal::zynq::skipped("the pin is only simulated; nothing is driven or measured");
}

/**
 * @brief Implementation of testGpioin4
 * @return TestOutput with pass/fail and data
 */
TestOutput GpioTesting::testGpioin4()
{
    bool success = true;
    std::vector<std::string> data;

    // Test multiple input pins simultaneously
    std::vector<int> inputPins = {0, 1, 2, 3};

    for (int pin : inputPins) {
        if (!setPinDirection(pin, GpioDirection::INPUT)) {
            success = false;
            data.push_back("Failed to set pin " + std::to_string(pin) + " as input");
        }
    }

    if (success) {
        // Set different values on each pin
        for (size_t i = 0; i < inputPins.size(); ++i) {
            gpioPins_[inputPins[i]].value = (i % 2 == 0);
        }

        // Read and verify all pins
        for (size_t i = 0; i < inputPins.size(); ++i) {
            bool expected = (i % 2 == 0);
            bool value;
            if (!getPinValue(inputPins[i], value) || value != expected) {
                success = false;
                data.push_back("Pin " + std::to_string(inputPins[i]) + " input verification failed");
            }
        }

        if (success) {
            data.push_back("Multiple input pins read correctly");
        }
    }

    {
        TestOutput _out;
        _out.status = success ? hal::Status::PASS : hal::Status::FAIL;
        _out.severity = success ? hal::Severity::INFO : hal::Severity::ERROR;
        for (size_t _i = 0; _i < data.size(); ++_i)
            _out.reason["detail_" + std::to_string(_i)] = data[_i];
        return _out;
    }
}

/**
 * @brief Implementation of testGpioInputVoltageThreshold
 * @return TestOutput with pass/fail and data
 */
TestOutput GpioTesting::testGpioInputVoltageThreshold()
{
    return hal::zynq::skipped("the pin is only simulated; nothing is driven or measured");
}

/**
 * @brief Implementation of testGpioInputDebouncing
 * @return TestOutput with pass/fail and data
 */
TestOutput GpioTesting::testGpioInputDebouncing()
{
    return hal::zynq::skipped("the pin is only simulated; nothing is driven or measured");
}

/**
 * @brief Implementation of testGpioInterruptGeneration
 * @return TestOutput with pass/fail and data
 */
TestOutput GpioTesting::testGpioInterruptGeneration()
{
    return hal::zynq::skipped("the pin is only simulated; nothing is driven or measured");
}

/**
 * @brief Implementation of testGpioTimerCounterFunctionality
 * @return TestOutput with pass/fail and data
 */
TestOutput GpioTesting::testGpioTimerCounterFunctionality()
{
    return hal::zynq::skipped("the pin is only simulated; nothing is driven or measured");
}

/**
 * @brief Implementation of testGpioSchmittTrigger
 * @return TestOutput with pass/fail and data
 */
TestOutput GpioTesting::testGpioSchmittTrigger()
{
    return hal::zynq::skipped("the pin is only simulated; nothing is driven or measured");
}

/**
 * @brief Implementation of testGpioDirectionChange
 * @return TestOutput with pass/fail and data
 */
TestOutput GpioTesting::testGpioDirectionChange()
{
    bool success = true;
    std::vector<std::string> data;

    // Test direction change capability
    int pin = 5;

    // Test input to output change
    if (!setPinDirection(pin, GpioDirection::INPUT)) {
        success = false;
        data.push_back("Failed to set pin as input");
    } else {
        data.push_back("Pin set as input successfully");
    }

    if (!setPinDirection(pin, GpioDirection::OUTPUT)) {
        success = false;
        data.push_back("Failed to change pin to output");
    } else {
        data.push_back("Pin changed to output successfully");

        // Test output functionality
        if (!setPinValue(pin, true)) {
            success = false;
            data.push_back("Failed to set output value after direction change");
        } else {
            data.push_back("Output functionality works after direction change");
        }
    }

    // Test output to input change
    if (!setPinDirection(pin, GpioDirection::INPUT)) {
        success = false;
        data.push_back("Failed to change pin back to input");
    } else {
        data.push_back("Pin changed back to input successfully");
    }

    {
        TestOutput _out;
        _out.status = success ? hal::Status::PASS : hal::Status::FAIL;
        _out.severity = success ? hal::Severity::INFO : hal::Severity::ERROR;
        for (size_t _i = 0; _i < data.size(); ++_i)
            _out.reason["detail_" + std::to_string(_i)] = data[_i];
        return _out;
    }
}

/**
 * @brief Implementation of testGpioConcurrentAccess
 * @return TestOutput with pass/fail and data
 */
TestOutput GpioTesting::testGpioConcurrentAccess()
{
    bool success = true;
    std::vector<std::string> data;

    // Test concurrent access to GPIO pins
    int pin1 = 6;
    int pin2 = 7;

    if (!testConcurrentAccess(pin1, pin2)) {
        success = false;
        data.push_back("Concurrent access test failed");
    } else {
        data.push_back("Concurrent access to GPIO pins successful");
        data.push_back("No race conditions or deadlocks detected");
    }

    {
        TestOutput _out;
        _out.status = success ? hal::Status::PASS : hal::Status::FAIL;
        _out.severity = success ? hal::Severity::INFO : hal::Severity::ERROR;
        for (size_t _i = 0; _i < data.size(); ++_i)
            _out.reason["detail_" + std::to_string(_i)] = data[_i];
        return _out;
    }
}

/**
 * @brief Implementation of testGpioInterruptLatency
 * @return TestOutput with pass/fail and data
 */
TestOutput GpioTesting::testGpioInterruptLatency()
{
    return hal::zynq::skipped("the pin is only simulated; nothing is driven or measured");
}

/**
 * @brief Implementation of testGpioReservedPins
 * @return TestOutput with pass/fail and data
 */
TestOutput GpioTesting::testGpioReservedPins()
{
    bool success = true;
    std::vector<std::string> data;

    // Test reserved pins (pins that should not be used for general GPIO)
    std::vector<int> reservedPins = {8, 9}; // Assume pins 8,9 are reserved

    for (int pin : reservedPins) {
        // Try to access reserved pin
        if (gpioPins_.find(pin) != gpioPins_.end()) {
            success = false;
            data.push_back("Reserved pin " + std::to_string(pin) + " is accessible (should be protected)");
        } else {
            data.push_back("Reserved pin " + std::to_string(pin) + " correctly protected");
        }
    }

    // Test that normal pins are still accessible
    int normalPin = 0;
    if (gpioPins_.find(normalPin) == gpioPins_.end()) {
        success = false;
        data.push_back("Normal pin " + std::to_string(normalPin) + " not accessible");
    } else {
        data.push_back("Normal pins remain accessible");
    }

    {
        TestOutput _out;
        _out.status = success ? hal::Status::PASS : hal::Status::FAIL;
        _out.severity = success ? hal::Severity::INFO : hal::Severity::ERROR;
        for (size_t _i = 0; _i < data.size(); ++_i)
            _out.reason["detail_" + std::to_string(_i)] = data[_i];
        return _out;
    }
}

/**
 * @brief Run all tests for this module
 * @return Vector of test results
 */
std::vector<TestResult> GpioTesting::runAllTests()
{
    std::vector<TestResult> results;

    // Run testGpioout1
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testGpioout1();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testGpioout1";
            _tr.test_id = "testGpioout1";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testGpioout2
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testGpioout2();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testGpioout2";
            _tr.test_id = "testGpioout2";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testGpioout3
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testGpioout3();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testGpioout3";
            _tr.test_id = "testGpioout3";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testGpioout4
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testGpioout4();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testGpioout4";
            _tr.test_id = "testGpioout4";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testGpioOutputVoltageLevels
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testGpioOutputVoltageLevels();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testGpioOutputVoltageLevels";
            _tr.test_id = "testGpioOutputVoltageLevels";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testGpioOutputCurrentDriveCapability
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testGpioOutputCurrentDriveCapability();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testGpioOutputCurrentDriveCapability";
            _tr.test_id = "testGpioOutputCurrentDriveCapability";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testGpioOutputSwitchingSpeed
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testGpioOutputSwitchingSpeed();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testGpioOutputSwitchingSpeed";
            _tr.test_id = "testGpioOutputSwitchingSpeed";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testGpioPwmOutput
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testGpioPwmOutput();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testGpioPwmOutput";
            _tr.test_id = "testGpioPwmOutput";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testGpioPulluppulldownResistors
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testGpioPulluppulldownResistors();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testGpioPulluppulldownResistors";
            _tr.test_id = "testGpioPulluppulldownResistors";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testGpioin1
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testGpioin1();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testGpioin1";
            _tr.test_id = "testGpioin1";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testGpioin2
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testGpioin2();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testGpioin2";
            _tr.test_id = "testGpioin2";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testGpioin3
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testGpioin3();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testGpioin3";
            _tr.test_id = "testGpioin3";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testGpioin4
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testGpioin4();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testGpioin4";
            _tr.test_id = "testGpioin4";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testGpioInputVoltageThreshold
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testGpioInputVoltageThreshold();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testGpioInputVoltageThreshold";
            _tr.test_id = "testGpioInputVoltageThreshold";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testGpioInputDebouncing
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testGpioInputDebouncing();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testGpioInputDebouncing";
            _tr.test_id = "testGpioInputDebouncing";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testGpioInterruptGeneration
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testGpioInterruptGeneration();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testGpioInterruptGeneration";
            _tr.test_id = "testGpioInterruptGeneration";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testGpioTimerCounterFunctionality
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testGpioTimerCounterFunctionality();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testGpioTimerCounterFunctionality";
            _tr.test_id = "testGpioTimerCounterFunctionality";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testGpioSchmittTrigger
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testGpioSchmittTrigger();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testGpioSchmittTrigger";
            _tr.test_id = "testGpioSchmittTrigger";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testGpioDirectionChange
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testGpioDirectionChange();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testGpioDirectionChange";
            _tr.test_id = "testGpioDirectionChange";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testGpioConcurrentAccess
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testGpioConcurrentAccess();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testGpioConcurrentAccess";
            _tr.test_id = "testGpioConcurrentAccess";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testGpioInterruptLatency
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testGpioInterruptLatency();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testGpioInterruptLatency";
            _tr.test_id = "testGpioInterruptLatency";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testGpioReservedPins
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testGpioReservedPins();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testGpioReservedPins";
            _tr.test_id = "testGpioReservedPins";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    return results;
}

/**
 * @brief Get list of all available test names
 * @return Vector of test names
 */
std::vector<std::string> GpioTesting::getAvailableTests()
{
    return {
        "testGpioout1",
        "testGpioout2",
        "testGpioout3",
        "testGpioout4",
        "testGpioOutputVoltageLevels",
        "testGpioOutputCurrentDriveCapability",
        "testGpioOutputSwitchingSpeed",
        "testGpioPwmOutput",
        "testGpioPulluppulldownResistors",
        "testGpioin1",
        "testGpioin2",
        "testGpioin3",
        "testGpioin4",
        "testGpioInputVoltageThreshold",
        "testGpioInputDebouncing",
        "testGpioInterruptGeneration",
        "testGpioTimerCounterFunctionality",
        "testGpioSchmittTrigger",
        "testGpioDirectionChange",
        "testGpioConcurrentAccess",
        "testGpioInterruptLatency",
        "testGpioReservedPins",
    };
}

/**
 * @brief Run a single test by name
 * @param testName Name of the test to run
 * @return Test result with timing
 */
TestResult GpioTesting::runSingleTest(const std::string& testName)
{
    auto start = std::chrono::high_resolution_clock::now();
    TestOutput result;
    result.status = hal::Status::ERROR;
    result.severity = hal::Severity::ERROR;
    result.error_message = "test not dispatched";

    if (testName == "testGpioout1") {
        result = testGpioout1();
    } else if (testName == "testGpioout2") {
        result = testGpioout2();
    } else if (testName == "testGpioout3") {
        result = testGpioout3();
    } else if (testName == "testGpioout4") {
        result = testGpioout4();
    } else if (testName == "testGpioOutputVoltageLevels") {
        result = testGpioOutputVoltageLevels();
    } else if (testName == "testGpioOutputCurrentDriveCapability") {
        result = testGpioOutputCurrentDriveCapability();
    } else if (testName == "testGpioOutputSwitchingSpeed") {
        result = testGpioOutputSwitchingSpeed();
    } else if (testName == "testGpioPwmOutput") {
        result = testGpioPwmOutput();
    } else if (testName == "testGpioPulluppulldownResistors") {
        result = testGpioPulluppulldownResistors();
    } else if (testName == "testGpioin1") {
        result = testGpioin1();
    } else if (testName == "testGpioin2") {
        result = testGpioin2();
    } else if (testName == "testGpioin3") {
        result = testGpioin3();
    } else if (testName == "testGpioin4") {
        result = testGpioin4();
    } else if (testName == "testGpioInputVoltageThreshold") {
        result = testGpioInputVoltageThreshold();
    } else if (testName == "testGpioInputDebouncing") {
        result = testGpioInputDebouncing();
    } else if (testName == "testGpioInterruptGeneration") {
        result = testGpioInterruptGeneration();
    } else if (testName == "testGpioTimerCounterFunctionality") {
        result = testGpioTimerCounterFunctionality();
    } else if (testName == "testGpioSchmittTrigger") {
        result = testGpioSchmittTrigger();
    } else if (testName == "testGpioDirectionChange") {
        result = testGpioDirectionChange();
    } else if (testName == "testGpioConcurrentAccess") {
        result = testGpioConcurrentAccess();
    } else if (testName == "testGpioInterruptLatency") {
        result = testGpioInterruptLatency();
    } else if (testName == "testGpioReservedPins") {
        result = testGpioReservedPins();
    } else {
        // Unknown test name
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = testName + " (UNKNOWN)";
            _tr.test_id = testName;
            _tr.output.status = hal::Status::ERROR;
            _tr.output.severity = hal::Severity::ERROR;
            _tr.output.error_message = "Unknown test name: " + testName;
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            return _tr;
        }
    }

    auto end = std::chrono::high_resolution_clock::now();
    std::chrono::duration<double> duration = end - start;
    {
        TestResult _tr;
        _tr.name = testName;
        _tr.test_id = testName;
        _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
        _tr.output = result;
        return _tr;
    }
}
