
/**
 * @file main.cpp
 * @brief Multithreaded numerical approximation of PI.
 * @author Piotr Majchrzak
 *
 * @details
 * The program approximates the mathematical constant PI
 * using the midpoint rectangle integration method.
 *
 * The following definite integral is evaluated:
 *
 * @f[
 * \pi = \int_0^1 \frac{4}{1+x^2}\,dx
 * @f]
 *
 * The integration interval is divided into equally sized
 * subintervals distributed among independent worker threads.
 *
 * The program uses the C++17 standard, std::thread,
 * lambda expressions and std::chrono::steady_clock.
 *
 * @note The program supports between 1 and 50 threads.
 * @note All computations use double-precision arithmetic.
 * @note The output format is compatible with benchmark.py.
 */

#include <iostream>
#include <iomanip>
#include <cstdint>
#include <vector>
#include <thread>
#include <chrono>
#include <string_view>
#include <charconv>
#include <system_error>
#include <exception>

/**
 * @brief Main entry point of the application.
 *
 * @details
 * Validates command-line arguments, prepares computational
 * resources, distributes integration intervals among worker
 * threads, calculates PI and reports the execution time.
 *
 * Each worker calculates an independent partial sum.
 * After all threads finish, their results are combined
 * into the final approximation of PI.
 *
 * @param argc Number of command-line arguments,
 * including the executable name.
 *
 * @param argv Array of command-line arguments:
 * - argv[0]: executable name.
 * - argv[1]: number of integration intervals.
 * - argv[2]: number of worker threads.
 *
 * @return 0 if the computation completes successfully.
 * @return 1 if input validation or resource initialization fails.
 *
 * @note Execution time includes memory allocation,
 * thread creation, numerical integration, thread
 * synchronization and final result reduction.
 *
 * @note Argument validation and console output are
 * excluded from the execution time measurement.
 */
int main(int argc, char* argv[])
{
    /**
     * @brief Maximum supported number of integration intervals.
     *
     * @details
     * The limit is based on the precision of the double type.
     * It ensures that midpoint indices of the form i + 0.5
     * remain exactly representable in IEEE 754 binary64.
     *
     * @note This does not eliminate floating-point rounding
     * errors in subsequent arithmetic operations.
     */
    constexpr std::uint64_t maxIntervals =
        std::uint64_t{1} << 52;

    /**
     * @brief Maximum supported number of worker threads.
     */
    constexpr std::uint64_t maxThreads = 50;

    /**
     * @brief Command-line argument count validation.
     *
     * @details
     * Exactly two user-provided arguments are required:
     * the number of intervals and the number of threads.
     */
    if (argc != 3)
    {
        std::cerr << "Usage: " << argv[0]
                  << " <intervals> <threads>\n";

        return 1;
    }

    /**
     * @brief Total number of integration intervals.
     *
     * @note A 64-bit unsigned integer supports interval
     * counts exceeding the range of a signed 32-bit integer.
     */
    std::uint64_t intervals = 0;

    /**
     * @brief Number of worker threads used for integration.
     */
    std::uint64_t threadCount = 0;

    /**
     * @brief Parses an unsigned integer argument.
     *
     * @details
     * This lambda expression converts a string representation
     * of an unsigned integer using std::from_chars.
     *
     * The conversion is accepted only if the entire argument
     * has been parsed successfully and the resulting value
     * fits within the range of std::uint64_t.
     *
     * @param argument String view containing the input argument.
     * @param value Reference to the variable receiving the result.
     *
     * @return true if the entire argument is parsed successfully.
     * @return false if the argument is invalid or out of range.
     *
     * @note std::string_view avoids unnecessary string copies.
     * @note std::from_chars performs locale-independent parsing.
     */
    auto parseArgument = [](std::string_view argument,
                            std::uint64_t& value) -> bool
    {
        /// Pointer to the beginning of the input character range.
        const char* begin = argument.data();

        /// Pointer immediately following the input character range.
        const char* end = begin + argument.size();

        /// Result of the unsigned integer conversion.
        const auto result = std::from_chars(begin, end, value);

        return result.ec == std::errc{} && result.ptr == end;
    };

    /**
     * @brief Validates the requested number of intervals.
     *
     * @details
     * Rejects invalid, negative, zero and excessively large
     * values before numerical integration begins.
     */
    if (!parseArgument(argv[1], intervals) ||
        intervals == 0 || intervals > maxIntervals)
    {
        std::cerr << "Error: Number of intervals must be between 1 and "
                  << maxIntervals << ".\n";

        return 1;
    }

    /**
     * @brief Validates the requested number of threads.
     *
     * @details
     * The number of worker threads must belong to the
     * inclusive range from 1 to 50.
     */
    if (!parseArgument(argv[2], threadCount) ||
        threadCount < 1 || threadCount > maxThreads)
    {
        std::cerr << "Error: Number of threads must be between 1 and 50.\n";

        return 1;
    }

    /**
     * @brief Starting point of the execution time measurement.
     *
     * @details
     * std::chrono::steady_clock provides a monotonic clock
     * suitable for measuring elapsed execution time.
     *
     * @note The measurement starts before resource allocation
     * and worker thread creation.
     */
    const auto startTime = std::chrono::steady_clock::now();

    /**
     * @brief Width of a single integration subinterval.
     *
     * @details
     * For the integration interval [0, 1], the width is:
     *
     * @f[
     * h = \frac{1}{n}
     * @f]
     *
     * where n is the total number of integration intervals.
     */
    const double step = 1.0 / static_cast<double>(intervals);

    /**
     * @brief Container storing worker thread objects.
     *
     * @details
     * Each std::thread object represents an independent
     * execution thread responsible for a specific portion
     * of the numerical integration.
     *
     * @note All successfully created threads must be joined
     * before their objects are destroyed.
     */
    std::vector<std::thread> threads;

    /**
     * @brief Container storing partial integration sums.
     *
     * @details
     * Each worker thread writes its result to a unique
     * element identified by its thread index.
     *
     * @note The vector is allocated before worker threads
     * are created and is not resized during computation.
     *
     * @note Concurrent writes to distinct vector elements
     * do not require a mutex or atomic operations.
     */
    std::vector<double> partialSums;

    try
    {
        /**
         * @brief Reserves storage for worker thread objects.
         *
         * @details
         * Prevents unnecessary vector reallocations during
         * the creation of worker threads.
         */
        threads.reserve(threadCount);

        /**
         * @brief Allocates and initializes partial sums.
         *
         * @details
         * Creates one double-precision accumulator slot
         * for every requested worker thread.
         */
        partialSums.resize(threadCount, 0.0);

        /**
         * @brief Base number of intervals assigned to each thread.
         *
         * @details
         * The base workload is calculated using integer division:
         *
         * @f[
         * q = \left\lfloor \frac{n}{p} \right\rfloor
         * @f]
         *
         * where n is the number of intervals and p is
         * the number of worker threads.
         */
        const std::uint64_t base = intervals / threadCount;

        /**
         * @brief Number of remaining integration intervals.
         *
         * @details
         * The remainder is calculated as:
         *
         * @f[
         * r = n \bmod p
         * @f]
         *
         * The first r threads receive one additional interval.
         * This ensures that workloads differ by at most
         * one integration interval.
         */
        const std::uint64_t remainder = intervals % threadCount;

        /**
         * @brief Inclusive starting index of the current range.
         *
         * @details
         * Updated after each thread is created to ensure
         * contiguous and non-overlapping integration ranges.
         */
        std::uint64_t begin = 0;

        /**
         * @brief Creates and assigns work to all worker threads.
         *
         * @details
         * Each thread receives a contiguous half-open range
         * [begin, end).
         *
         * The complete partition covers every integration
         * interval exactly once, without gaps or overlaps.
         *
         * @note If the number of threads exceeds the number
         * of intervals, some threads receive empty ranges.
         */
        for (std::uint64_t t = 0; t < threadCount; ++t)
        {
            /**
             * @brief Number of intervals assigned to this thread.
             *
             * @details
             * Threads with an index smaller than remainder
             * receive one additional integration interval.
             */
            const std::uint64_t count =
                base + (t < remainder ? 1 : 0);

            /**
             * @brief Exclusive ending index of the current range.
             */
            const std::uint64_t end = begin + count;

            /**
             * @brief Creates a worker thread using a lambda expression.
             *
             * @details
             * The worker evaluates the integrand at the midpoint
             * of each assigned subinterval and accumulates
             * the resulting values.
             *
             * Lambda captures:
             * - begin: inclusive starting index, captured by value.
             * - end: exclusive ending index, captured by value.
             * - step: subinterval width, captured by value.
             * - t: worker thread index, captured by value.
             * - partialSums: result vector, captured by reference.
             *
             * The partial sum is calculated as:
             *
             * @f[
             * S_t = \sum_{i=begin}^{end-1}
             * \frac{4}{1+x_i^2}
             * @f]
             *
             * @return The worker lambda returns void.
             *
             * @note The lambda takes no explicit parameters.
             * @note Each worker writes to a unique result slot.
             * @note Captured range boundaries remain unchanged
             * throughout the worker's execution.
             */
            threads.emplace_back(
                [begin, end, step, t, &partialSums]()
                {
                    /**
                     * @brief Thread-local integration accumulator.
                     *
                     * @details
                     * Stores the sum of function evaluations
                     * calculated by the current worker.
                     *
                     * @note Local accumulation avoids repeated
                     * writes to shared memory during integration.
                     */
                    double localSum = 0.0;

                    /**
                     * @brief Evaluates all assigned subintervals.
                     *
                     * @details
                     * The midpoint rectangle method evaluates
                     * the integrand at the center of each
                     * integration subinterval.
                     */
                    for (std::uint64_t i = begin; i < end; ++i)
                    {
                        /**
                         * @brief Midpoint of the current subinterval.
                         *
                         * @details
                         * Calculated using the formula:
                         *
                         * @f[
                         * x_i = (i + 0.5)h
                         * @f]
                         */
                        const double x =
                            (static_cast<double>(i) + 0.5) * step;

                        /**
                         * @brief Evaluates and accumulates the integrand.
                         *
                         * @details
                         * The evaluated mathematical function is:
                         *
                         * @f[
                         * f(x_i) = \frac{4}{1+x_i^2}
                         * @f]
                         *
                         * Multiplication by the subinterval width
                         * is performed after the final reduction.
                         */
                        localSum += 4.0 / (1.0 + x * x);
                    }

                    /**
                     * @brief Stores the completed partial sum.
                     *
                     * @note Each worker performs only one write
                     * to its assigned element of the shared vector.
                     * This minimizes potential false sharing.
                     */
                    partialSums[t] = localSum;
                }
            );

            /**
             * @brief Advances the starting index for the next worker.
             *
             * @details
             * The next range starts exactly where the current
             * half-open range ends.
             */
            begin = end;
        }
    }
    catch (const std::exception& exception)
    {
        /**
         * @brief Handles resource allocation and thread creation errors.
         *
         * @details
         * If an exception occurs during initialization or
         * worker creation, all successfully created threads
         * are joined before the program terminates.
         *
         * @note Destroying a joinable std::thread object
         * would invoke std::terminate.
         */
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

    /**
     * @brief Synchronizes all worker threads.
     *
     * @details
     * The calling thread waits until every worker completes
     * its assigned integration range.
     *
     * Successful completion of join() establishes the
     * synchronization required to safely read partial results.
     *
     * @note No partial result is read before all worker
     * threads have completed their execution.
     */
    for (auto& thread : threads)
    {
        thread.join();
    }

    /**
     * @brief Global accumulator for all partial integration sums.
     *
     * @details
     * The accumulator combines results produced by
     * individual worker threads.
     */
    double totalSum = 0.0;

    /**
     * @brief Performs sequential reduction of partial sums.
     *
     * @details
     * The final unscaled sum is calculated as:
     *
     * @f[
     * S = \sum_{t=0}^{p-1} S_t
     * @f]
     *
     * where p is the number of worker threads.
     *
     * @note The reduction requires O(p) operations.
     */
    for (const double partialSum : partialSums)
    {
        totalSum += partialSum;
    }

    /**
     * @brief Final numerical approximation of PI.
     *
     * @details
     * The accumulated function values are multiplied
     * by the width of a single integration subinterval:
     *
     * @f[
     * \pi \approx h \cdot S
     * @f]
     *
     * Equivalently:
     *
     * @f[
     * \pi \approx h \sum_{i=0}^{n-1}
     * \frac{4}{1+((i+0.5)h)^2}
     * @f]
     *
     * @note The midpoint integration method has a theoretical
     * discretization error of order O(n^{-2}).
     *
     * @note Floating-point rounding errors may affect
     * the final numerical accuracy.
     */
    const double pi = totalSum * step;

    /**
     * @brief Ending point of the execution time measurement.
     *
     * @details
     * Recorded immediately after the final approximation
     * of PI has been calculated.
     *
     * @note Console output is excluded from the measurement.
     */
    const auto endTime = std::chrono::steady_clock::now();

    /**
     * @brief Total elapsed computation time in seconds.
     *
     * @details
     * Converts the difference between the ending and starting
     * clock points into a floating-point duration.
     *
     * @f[
     * T = t_{end} - t_{start}
     * @f]
     */
    const std::chrono::duration<double> elapsedTime =
        endTime - startTime;

    /**
     * @brief Configures fixed-point numerical output.
     */
    std::cout << std::fixed;

    /**
     * @brief Displays the computational configuration.
     *
     * @note The output labels must remain compatible
     * with the automated Python benchmarking script.
     */
    std::cout << "Intervals: " << intervals << '\n';
    std::cout << "Threads:   " << threadCount << '\n';

    /**
     * @brief Displays the calculated approximation of PI.
     *
     * @details
     * The result is displayed using 15 decimal places.
     *
     * @note Display precision does not guarantee that all
     * printed digits are mathematically accurate.
     */
    std::cout << std::setprecision(15);
    std::cout << "PI:        " << pi << '\n';

    /**
     * @brief Displays the measured execution time.
     *
     * @details
     * The execution time is expressed in seconds
     * with six decimal places.
     *
     * @note The output is parsed directly by benchmark.py
     * during automated performance measurements.
     */
    std::cout << std::setprecision(6);
    std::cout << "Time:      " << elapsedTime.count()
              << " s\n";

    /**
     * @brief Indicates successful program termination.
     */
    return 0;
}
