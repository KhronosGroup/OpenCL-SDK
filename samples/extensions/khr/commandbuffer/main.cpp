/*
 * Copyright (c) 2026 The Khronos Group Inc.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

// OpenCL SDK includes
#include <CL/Utils/Context.hpp>
#include <CL/Utils/Device.hpp>
#include <CL/Utils/File.hpp>
#include <CL/SDK/Context.hpp>
#include <CL/SDK/Options.hpp>
#include <CL/SDK/CLI.hpp>
#include <CL/SDK/Random.hpp>

// STL includes
#include <iostream>
#include <random>
#include <tuple> // std::make_tuple
#include <vector>

// TCLAP includes
#include <tclap/CmdLine.h>

// Sample-specific options
struct CommandBufferOptions
{
    size_t length;
    size_t iterations;
};

// Add options to CLI parsing SDK utility
template <> auto cl::sdk::parse<CommandBufferOptions>()
{
    return std::make_tuple(std::make_shared<TCLAP::ValueArg<size_t>>(
                               "l", "length", "Length of input", false,
                               1'048'576, "positive integral"),
                           std::make_shared<TCLAP::ValueArg<size_t>>(
                               "i", "iterations",
                               "Number of times to run the command buffer",
                               false, 10, "positive integral"));
}
template <>
CommandBufferOptions cl::sdk::comprehend<CommandBufferOptions>(
    std::shared_ptr<TCLAP::ValueArg<size_t>> length_arg,
    std::shared_ptr<TCLAP::ValueArg<size_t>> iterations_arg)
{
    return CommandBufferOptions{ length_arg->getValue(),
                                 iterations_arg->getValue() };
}

// Return the first device of the given type that supports the extension, or
// a null device if there is none
cl::Device find_device_with_extension(const char* extension,
                                      cl_device_type type)
{
    std::vector<cl::Platform> platforms;
    cl::Platform::get(&platforms);
    for (const auto& platform : platforms)
    {
        std::vector<cl::Device> devices;
        platform.getDevices(type, &devices);
        for (const auto& device : devices)
            if (cl::util::supports_extension(device, extension)) return device;
    }
    return cl::Device{};
}

int main(int argc, char* argv[])
{
    try
    {
        // Parse command-line options
        auto opts = cl::sdk::parse_cli<cl::sdk::options::Diagnostic,
                                       cl::sdk::options::SingleDevice,
                                       CommandBufferOptions>(argc, argv);
        const auto& diag_opts = std::get<0>(opts);
        const auto& dev_opts = std::get<1>(opts);
        const auto& cmdbuf_opts = std::get<2>(opts);

        // Create runtime objects based on user preference or default
        cl::Context context = cl::sdk::get_context(dev_opts.triplet);
        cl::Device device = context.getInfo<CL_CONTEXT_DEVICES>().at(0);

        // If the selected device can't run command buffers, use the first
        // device of the selected type that can
        if (!cl::util::supports_extension(device, "cl_khr_command_buffer"))
        {
            std::cout << device.getInfo<CL_DEVICE_NAME>()
                      << " does not support cl_khr_command_buffer."
                      << std::endl;
            const cl_device_type type =
                dev_opts.triplet.dev_type == CL_DEVICE_TYPE_DEFAULT
                ? CL_DEVICE_TYPE_ALL
                : dev_opts.triplet.dev_type;
            device = find_device_with_extension("cl_khr_command_buffer", type);
            if (!device())
            {
                std::cout << "No OpenCL device of the selected type supports "
                             "cl_khr_command_buffer."
                          << std::endl;
                return 0;
            }
            std::cout << "Falling back to " << device.getInfo<CL_DEVICE_NAME>()
                      << "." << std::endl;
            context = cl::Context{ device };
        }
        cl::Platform platform{ device.getInfo<CL_DEVICE_PLATFORM>() };

        if (!diag_opts.quiet)
        {
            std::cout << "Selected platform: "
                      << platform.getInfo<CL_PLATFORM_VENDOR>() << "\n"
                      << "Selected device: " << device.getInfo<CL_DEVICE_NAME>()
                      << "\n"
                      << std::endl;
        }

        // Some devices need queue properties to run command buffers. The queue
        // may be out-of-order, so the commands enqueued on it below are
        // ordered with events.
        cl::CommandQueue queue{
            context, device,
            device.getInfo<
                CL_DEVICE_COMMAND_BUFFER_REQUIRED_QUEUE_PROPERTIES_KHR>()
        };

        // Compile kernels
        cl::Program program{
            context, cl::util::read_exe_relative_text_file("commandbuffer.cl")
        };
        program.build(device);
        cl::Kernel square{ program, "square" };
        cl::Kernel add{ program, "add" };

        // Initialize host-side storage
        const auto length = cmdbuf_opts.length;
        const auto bytes = length * sizeof(cl_int);

        // fill_with_random copies prng, so the engine is captured by reference
        // for each call to get new numbers
        std::default_random_engine engine{};
        std::uniform_int_distribution<cl_int> dist{ -1000, 1000 };
        auto prng = [&]() { return dist(engine); };

        std::vector<cl_int> arr_x(length), arr_y(length), arr_out(length);
        cl::sdk::fill_with_random(prng, arr_y);

        // Initialize device-side storage
        cl::Buffer buf_x{ context, CL_MEM_READ_ONLY, bytes },
            buf_y{ context, std::begin(arr_y), std::end(arr_y), true },
            buf_tmp{ context, CL_MEM_READ_WRITE, bytes },
            buf_out{ context, CL_MEM_WRITE_ONLY, bytes };

        // Kernel arguments are captured when a command is recorded
        square.setArg(0, buf_x);
        square.setArg(1, buf_tmp);
        add.setArg(0, buf_tmp);
        add.setArg(1, buf_y);
        add.setArg(2, buf_out);

        // Record both kernels once. add waits for square through a sync point,
        // which is needed when the queue is out-of-order.
        cl::CommandBufferKhr command_buffer{ { queue } };
        cl_sync_point_khr square_done;
        command_buffer.commandNDRangeKernel(
            {}, square, cl::NullRange, cl::NDRange{ length }, cl::NullRange,
            nullptr, &square_done);
        std::vector<cl_sync_point_khr> wait_for_square{ square_done };
        command_buffer.commandNDRangeKernel({}, add, cl::NullRange,
                                            cl::NDRange{ length },
                                            cl::NullRange, &wait_for_square);
        command_buffer.finalizeCommandBuffer();

        // Run the command buffer several times, with new input each time
        std::vector<cl::CommandQueue> queues{ queue };
        for (size_t it = 0; it < cmdbuf_opts.iterations; ++it)
        {
            cl::sdk::fill_with_random(prng, arr_x);
            std::vector<cl::Event> written(1), done(1);
            queue.enqueueWriteBuffer(buf_x, CL_FALSE, 0, bytes, arr_x.data(),
                                     nullptr, &written[0]);
            command_buffer.enqueueCommandBuffer(queues, &written, &done[0]);
            queue.enqueueReadBuffer(buf_out, CL_TRUE, 0, bytes, arr_out.data(),
                                    &done);

            for (size_t i = 0; i < length; ++i)
                if (arr_out[i] != arr_x[i] * arr_x[i] + arr_y[i])
                    throw std::runtime_error{ "Verification FAILED!" };
        }

        std::cout << "Ran the command buffer " << cmdbuf_opts.iterations
                  << " times. Verification passed." << std::endl;

        return 0;
    } catch (cl::util::Error& e)
    {
        std::cerr << "OpenCL Utils error: " << e.what() << std::endl;
        std::exit(e.err());
    } catch (cl::BuildError& e)
    {
        std::cerr << "OpenCL runtime error: " << e.what() << std::endl;
        for (auto& build_log : e.getBuildLog())
        {
            std::cerr << "\tBuild log for device: "
                      << build_log.first.getInfo<CL_DEVICE_NAME>() << "\n"
                      << std::endl;
            std::cerr << build_log.second << "\n" << std::endl;
        }
        std::exit(e.err());
    } catch (cl::Error& e)
    {
        std::cerr << "OpenCL runtime error: " << e.what() << std::endl;
        std::exit(e.err());
    } catch (std::exception& e)
    {
        std::cerr << "Error: " << e.what() << std::endl;
        std::exit(EXIT_FAILURE);
    }

    return 0;
}
