/**
 * @file deep_learning_accelerator_lib.cpp
 * @brief DeepLearningAcceleratorTesting for the Zynq UltraScale+ MPSoC
 * @author sandesh ghimire
 * @copyright (C) SOCCENTRIC LLC
 *
 * The Kria K26 has no hard neural accelerator. A Vitis AI DPU exists only when
 * the loaded PL design provides one, and driving it needs that design's runtime
 * and model, so every test reports SKIPPED until it is done on a board.
 */

#include "deep_learning_accelerator_lib.h"
#include "platform/zynq_board.h"

#include <chrono>
#include <string>
#include <unistd.h>
#include <vector>

/** Say whether a DPU is there at all, then why it was not exercised. */
static TestOutput dpuNotTested()
{
    if (access("/dev/dpu", F_OK) != 0)
        return hal::zynq::skipped("no DPU (/dev/dpu); the K26 has one only when the PL design provides it");
    return hal::zynq::skipped("a DPU is present (/dev/dpu) but running it needs Vitis AI and a model on the board");
}

DeepLearningAcceleratorTesting::DeepLearningAcceleratorTesting()
{
}

DeepLearningAcceleratorTesting::~DeepLearningAcceleratorTesting()
{
}

TestOutput DeepLearningAcceleratorTesting::testDla1Functionality()
{
    return dpuNotTested();
}

TestOutput DeepLearningAcceleratorTesting::testDla2Functionality()
{
    return dpuNotTested();
}

TestOutput DeepLearningAcceleratorTesting::testDualDlaConcurrentOperation()
{
    return dpuNotTested();
}

TestOutput DeepLearningAcceleratorTesting::testDlaClockFrequency()
{
    return dpuNotTested();
}

TestOutput DeepLearningAcceleratorTesting::testDlaPowerConsumption()
{
    return dpuNotTested();
}

TestOutput DeepLearningAcceleratorTesting::testConvolutionOperations()
{
    return dpuNotTested();
}

TestOutput DeepLearningAcceleratorTesting::testDeconvolutionOperations()
{
    return dpuNotTested();
}

TestOutput DeepLearningAcceleratorTesting::testFullyConnectedLayers()
{
    return dpuNotTested();
}

TestOutput DeepLearningAcceleratorTesting::testActivationFunctions()
{
    return dpuNotTested();
}

TestOutput DeepLearningAcceleratorTesting::testPoolingOperations()
{
    return dpuNotTested();
}

TestOutput DeepLearningAcceleratorTesting::testBatchNormalization()
{
    return dpuNotTested();
}

TestOutput DeepLearningAcceleratorTesting::testElementwiseOperations()
{
    return dpuNotTested();
}

TestOutput DeepLearningAcceleratorTesting::testInt8Precision()
{
    return dpuNotTested();
}

TestOutput DeepLearningAcceleratorTesting::testFp16Precision()
{
    return dpuNotTested();
}

TestOutput DeepLearningAcceleratorTesting::testStructuredSparsitySupport()
{
    return dpuNotTested();
}

TestOutput DeepLearningAcceleratorTesting::testHardwareSchedulerOperation()
{
    return dpuNotTested();
}

TestOutput DeepLearningAcceleratorTesting::testDlaTopsVerification()
{
    return dpuNotTested();
}

TestOutput DeepLearningAcceleratorTesting::testDlaThroughputTesting()
{
    return dpuNotTested();
}

TestOutput DeepLearningAcceleratorTesting::testDlaLatencyMeasurements()
{
    return dpuNotTested();
}

TestOutput DeepLearningAcceleratorTesting::testDlaMemoryBandwidth()
{
    return dpuNotTested();
}

TestOutput DeepLearningAcceleratorTesting::testDlaThermalBehavior()
{
    return dpuNotTested();
}

std::vector<TestResult> DeepLearningAcceleratorTesting::runAllTests()
{
    std::vector<TestResult> results;

    // Run testDla1Functionality
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testDla1Functionality();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testDla1Functionality";
            _tr.test_id = "testDla1Functionality";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testDla2Functionality
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testDla2Functionality();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testDla2Functionality";
            _tr.test_id = "testDla2Functionality";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testDualDlaConcurrentOperation
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testDualDlaConcurrentOperation();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testDualDlaConcurrentOperation";
            _tr.test_id = "testDualDlaConcurrentOperation";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testDlaClockFrequency
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testDlaClockFrequency();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testDlaClockFrequency";
            _tr.test_id = "testDlaClockFrequency";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testDlaPowerConsumption
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testDlaPowerConsumption();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testDlaPowerConsumption";
            _tr.test_id = "testDlaPowerConsumption";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testConvolutionOperations
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testConvolutionOperations();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testConvolutionOperations";
            _tr.test_id = "testConvolutionOperations";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testDeconvolutionOperations
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testDeconvolutionOperations();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testDeconvolutionOperations";
            _tr.test_id = "testDeconvolutionOperations";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testFullyConnectedLayers
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testFullyConnectedLayers();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testFullyConnectedLayers";
            _tr.test_id = "testFullyConnectedLayers";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testActivationFunctions
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testActivationFunctions();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testActivationFunctions";
            _tr.test_id = "testActivationFunctions";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testPoolingOperations
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testPoolingOperations();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testPoolingOperations";
            _tr.test_id = "testPoolingOperations";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testBatchNormalization
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testBatchNormalization();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testBatchNormalization";
            _tr.test_id = "testBatchNormalization";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testElementwiseOperations
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testElementwiseOperations();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testElementwiseOperations";
            _tr.test_id = "testElementwiseOperations";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testInt8Precision
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testInt8Precision();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testInt8Precision";
            _tr.test_id = "testInt8Precision";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testFp16Precision
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testFp16Precision();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testFp16Precision";
            _tr.test_id = "testFp16Precision";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testStructuredSparsitySupport
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testStructuredSparsitySupport();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testStructuredSparsitySupport";
            _tr.test_id = "testStructuredSparsitySupport";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testHardwareSchedulerOperation
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testHardwareSchedulerOperation();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testHardwareSchedulerOperation";
            _tr.test_id = "testHardwareSchedulerOperation";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testDlaTopsVerification
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testDlaTopsVerification();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testDlaTopsVerification";
            _tr.test_id = "testDlaTopsVerification";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testDlaThroughputTesting
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testDlaThroughputTesting();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testDlaThroughputTesting";
            _tr.test_id = "testDlaThroughputTesting";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testDlaLatencyMeasurements
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testDlaLatencyMeasurements();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testDlaLatencyMeasurements";
            _tr.test_id = "testDlaLatencyMeasurements";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testDlaMemoryBandwidth
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testDlaMemoryBandwidth();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testDlaMemoryBandwidth";
            _tr.test_id = "testDlaMemoryBandwidth";
            _tr.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
            _tr.output = result;
            results.push_back(_tr);
        }
    }

    // Run testDlaThermalBehavior
    {
        auto start = std::chrono::high_resolution_clock::now();
        TestOutput result = testDlaThermalBehavior();
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> duration = end - start;
        {
            TestResult _tr;
            _tr.name = "testDlaThermalBehavior";
            _tr.test_id = "testDlaThermalBehavior";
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
std::vector<std::string> DeepLearningAcceleratorTesting::getAvailableTests()
{
    return {
        "testDla1Functionality",   "testDla2Functionality",     "testDualDlaConcurrentOperation", "testDlaClockFrequency",
        "testDlaPowerConsumption", "testConvolutionOperations", "testDeconvolutionOperations",    "testFullyConnectedLayers",
        "testActivationFunctions", "testPoolingOperations",     "testBatchNormalization",         "testElementwiseOperations",
        "testInt8Precision",       "testFp16Precision",         "testStructuredSparsitySupport",  "testHardwareSchedulerOperation",
        "testDlaTopsVerification", "testDlaThroughputTesting",  "testDlaLatencyMeasurements",     "testDlaMemoryBandwidth",
        "testDlaThermalBehavior",
    };
}

/**
 * @brief Run a single test by name
 * @param testName Name of the test to run
 * @return Test result with timing
 */
TestResult DeepLearningAcceleratorTesting::runSingleTest(const std::string& testName)
{
    auto start = std::chrono::high_resolution_clock::now();
    TestOutput result;
    result.status = hal::Status::ERROR;
    result.severity = hal::Severity::ERROR;
    result.error_message = "test not dispatched";

    if (testName == "testDla1Functionality") {
        result = testDla1Functionality();
    } else if (testName == "testDla2Functionality") {
        result = testDla2Functionality();
    } else if (testName == "testDualDlaConcurrentOperation") {
        result = testDualDlaConcurrentOperation();
    } else if (testName == "testDlaClockFrequency") {
        result = testDlaClockFrequency();
    } else if (testName == "testDlaPowerConsumption") {
        result = testDlaPowerConsumption();
    } else if (testName == "testConvolutionOperations") {
        result = testConvolutionOperations();
    } else if (testName == "testDeconvolutionOperations") {
        result = testDeconvolutionOperations();
    } else if (testName == "testFullyConnectedLayers") {
        result = testFullyConnectedLayers();
    } else if (testName == "testActivationFunctions") {
        result = testActivationFunctions();
    } else if (testName == "testPoolingOperations") {
        result = testPoolingOperations();
    } else if (testName == "testBatchNormalization") {
        result = testBatchNormalization();
    } else if (testName == "testElementwiseOperations") {
        result = testElementwiseOperations();
    } else if (testName == "testInt8Precision") {
        result = testInt8Precision();
    } else if (testName == "testFp16Precision") {
        result = testFp16Precision();
    } else if (testName == "testStructuredSparsitySupport") {
        result = testStructuredSparsitySupport();
    } else if (testName == "testHardwareSchedulerOperation") {
        result = testHardwareSchedulerOperation();
    } else if (testName == "testDlaTopsVerification") {
        result = testDlaTopsVerification();
    } else if (testName == "testDlaThroughputTesting") {
        result = testDlaThroughputTesting();
    } else if (testName == "testDlaLatencyMeasurements") {
        result = testDlaLatencyMeasurements();
    } else if (testName == "testDlaMemoryBandwidth") {
        result = testDlaMemoryBandwidth();
    } else if (testName == "testDlaThermalBehavior") {
        result = testDlaThermalBehavior();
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
