// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <algorithm>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <mutex>
#include <string>
#include <unordered_map>

namespace MaxDoF::Common::Utils
{
    struct ProfileStat
    {
        uint64_t count = 0;
        double totalMs = 0.0;
        double minMs = std::numeric_limits<double>::max();
        double maxMs = 0.0;

        void Add(double ms)
        {
            ++count;
            totalMs += ms;
            minMs = std::min(minMs, ms);
            maxMs = std::max(maxMs, ms);
        }

        double AvgMs() const { return count > 0 ? totalMs / static_cast<double>(count) : 0.0; }
    };

    class Profiler
    {
    public:
        class Scope
        {
        public:
            Scope(Profiler& owner, std::string name)
                : mOwner(owner)
                , mName(std::move(name))
                , mStart(std::chrono::steady_clock::now())
            {
            }

            ~Scope()
            {
                auto end = std::chrono::steady_clock::now();
                double ms = std::chrono::duration<double, std::milli>(end - mStart).count();
                mOwner.Record(mName, ms);
            }

            Scope(const Scope&) = delete;
            Scope& operator=(const Scope&) = delete;

        private:
            Profiler& mOwner;
            std::string mName;
            std::chrono::steady_clock::time_point mStart;
        };

        explicit Profiler(std::string outputFilename = "profile.txt", bool appendOnExit = false)
            : mOutputFilename(std::move(outputFilename))
            , mAppendOnExit(appendOnExit)
        {
        }

        ~Profiler()
        {
            if (!mOutputFilename.empty() && !mStats.empty())
                SaveToFile(mOutputFilename, mAppendOnExit, true);
        }

        Profiler(const Profiler&) = delete;
        Profiler& operator=(const Profiler&) = delete;

        [[nodiscard]] Scope Measure(std::string name)
        {
            return Scope(*this, std::move(name));
        }

        void Record(const std::string& name, double ms)
        {
            std::lock_guard lock(mMutex);
            mStats[name].Add(ms);
        }

        void Dump(std::ostream& out, bool reset = true)
        {
            std::unordered_map<std::string, ProfileStat> snapshot;
            {
                std::lock_guard lock(mMutex);
                if (reset)
                    snapshot.swap(mStats);
                else
                    snapshot = mStats;
            }

            out << std::fixed << std::setprecision(4);
            for (const auto& [name, st] : snapshot)
            {
                out << "[PROF] " << name
                    << ": avg=" << st.AvgMs() << " ms"
                    << ", min=" << st.minMs << " ms"
                    << ", max=" << st.maxMs << " ms"
                    << ", total=" << st.totalMs << " ms"
                    << ", count=" << st.count << "\n";
            }
        }

        bool SaveToFile(const std::string& filename, bool append = false, bool reset = true)
        {
            std::ofstream file(filename, append ? (std::ios::out | std::ios::app) : std::ios::out);
            if (!file.is_open())
                return false;

            Dump(file, reset);
            return true;
        }

        void PrintAndReset(std::ostream& out = std::cout)
        {
            Dump(out, true);
        }

    private:
        std::string mOutputFilename;
        bool mAppendOnExit = false;
        std::mutex mMutex;
        std::unordered_map<std::string, ProfileStat> mStats;
    };
}
