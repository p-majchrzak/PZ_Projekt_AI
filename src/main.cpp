
#include <iostream>
#include <iomanip>
#include <cstdint>
#include <vector>
#include <thread>
#include <chrono>
#include <string>
#include <charconv>
#include <stdexcept>

int main(int argc, char* argv[])
{
    if (argc != 3)
    {
        std::cerr << "Usage: " << argv[0]
                  << " <intervals> <threads>\n";
        return 1;
    }

    std::uint64_t intervals = 0;
    std::uint64_t threadCount = 0;

    // Parse command-line arguments.
    auto parseArgument = [](const std::string& argument,
                            std::uint64_t& value) -> bool
    {
        const char* begin = argument.data();
        const char* end = begin + argument.size();

        const auto result = std::from_chars(begin, end, value);

        return result.ec == std::errc{} && result.ptr == end;
    };

    if (!parseArgument(argv[1], intervals) || intervals == 0)
    {
        std::cerr << "Error: Invalid number of intervals.\n";
        return 1;
    }

    if (!parseArgument(argv[2], threadCount) ||
        threadCount < 1 || threadCount > 50)
    {
        std::cerr << "Error: Number of threads must be between 1 and 50.\n";
        return 1;
    }

    // Start measuring execution time.
    const auto startTime = std::chrono::steady_clock::now();

    const double step = 1.0 / static_cast<double>(intervals);

    std::vector<std::thread> threads;
    std::vector<double> partialSums(threadCount, 0.0);

    threads.reserve(threadCount);

    // Divide intervals between threads.
    const std::uint64_t base = intervals / threadCount;
    const std::uint64_t remainder = intervals % threadCount;

    std::uint64_t begin = 0;

    try
    {
        for (std::uint64_t t = 0; t < threadCount; ++t)
        {
            const std::uint64_t count =
                base + (t < remainder ? 1 : 0);

            const std::uint64_t end = begin + count;

            // Create a worker thread using a lambda expression.
            threads.emplace_back(
                [begin, end, step, t, &partialSums]()
                {
                    double localSum = 0.0;

                    // Midpoint rectangle integration.
                    for (std::uint64_t i = begin; i < end; ++i)
                    {
                        const double x =
                            (static_cast<double>(i) + 0.5) * step;

                        localSum += 4.0 / (1.0 + x * x);
                    }

                    partialSums[t] = localSum;
                }
            );

            begin = end;
        }
    }
    catch (const std::exception& exception)
    {
        for (auto& thread : threads)
        {
            if (thread.joinable())
            {
                thread.join();
            }
        }

        std::cerr << "Error: " << exception.what() << '\n';
        return 1;
    }

    // Wait for all worker threads.
    for (auto& thread : threads)
    {
        thread.join();
    }

    // Combine partial results.
    double totalSum = 0.0;

    for (const double partialSum : partialSums)
    {
        totalSum += partialSum;
    }

    const double pi = totalSum * step;

    // Stop measuring execution time.
    const auto endTime = std::chrono::steady_clock::now();

    const std::chrono::duration<double> elapsedTime =
        endTime - startTime;

    // Display results.
    std::cout << std::fixed;

    std::cout << "Intervals: " << intervals << '\n';
    std::cout << "Threads:   " << threadCount << '\n';

    std::cout << std::setprecision(15);
    std::cout << "PI:        " << pi << '\n';

    std::cout << std::setprecision(6);
    std::cout << "Time:      " << elapsedTime.count()
              << " s\n";

    return 0;
}
