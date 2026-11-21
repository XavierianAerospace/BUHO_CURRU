// Evidence harness for the BUHO_CURRU audit.
// Feeds samples through the UNMODIFIED production DataCleaner / FileHelper / SensorData
// exactly the way SensorManager::processRawData() does, and prints observable results.
// Run it from an empty working directory: the production code writes to "../data".
#include "DataCleaner.h"
#include "FileHelper.h"
#include "SensorData.h"

#include <QCoreApplication>
#include <QVector3D>
#include <QtDataVisualization/QScatterDataProxy>
#include <QtDataVisualization/QScatterDataItem>

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>
#include <string>
#include <vector>

namespace fs = std::filesystem;

static SensorData base(int i) {
    SensorData d{};
    d.latitude = 4.62834567; d.longitude = -74.06412345;
    d.date = "2026-11-20"; d.utc_time = "15:00:00.000";
    d.secs = float(i) * 0.2f; d.satellites = 9; d.hdop = 0.9f;
    d.Roll = 1.0f; d.Pitch = 1.0f; d.Yaw = 10.0f;
    d.Servo1 = d.Servo2 = d.Servo3 = d.Servo4 = 45.0f;
    d.AltDiff = 0.0f; d.pressure = 752.0f; d.temperature = 18.0f;
    return d;
}

// Same call sequence as SensorManager::processRawData (steps 2-3).
static SensorData feed(DataCleaner& c, const SensorData& in) {
    std::vector<SensorData> v = {in};
    c.clean(v);
    return v.back();
}

static std::string lastLineOf(const fs::path& p) {
    std::ifstream f(p);
    std::string line, last;
    while (std::getline(f, line)) if (!line.empty()) last = line;
    return last;
}

static fs::path newestSessionFile() {
    fs::path best; fs::file_time_type bt{};
    for (auto& e : fs::directory_iterator("../data")) {
        auto n = e.path().filename().string();
        if (n.rfind("clean_session_", 0) == 0 && e.last_write_time() >= bt) { bt = e.last_write_time(); best = e.path(); }
    }
    return best;
}

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    if (argc > 1 && std::string(argv[1]) == "exit-test") {
        // Mirrors production ownership: SensorManager (and its DataCleaner) is created with `new`
        // in main.cpp's lambda and never deleted; the process ends by returning from main().
        auto* leaked = new DataCleaner();
        for (int i = 0; i < 3; ++i) feed(*leaked, base(i));
        std::printf("exit-test: 3 samples written through DataCleaner, returning from main without delete\n");
        return 0;
    }
    std::mt19937 rng(42);
    std::normal_distribution<double> noise(0.0, 0.05);

    std::printf("=== E1: AltDiff ascent after a noisy pad phase (noise sd=0.05 m, +3 m/sample) ===\n");
    {
        DataCleaner c;
        for (int i = 0; i < 20; ++i) { auto d = base(i); d.AltDiff = float(noise(rng)); feed(c, d); }
        int passed = 0;
        for (int k = 1; k <= 120; ++k) {
            auto d = base(20 + k); d.AltDiff = float(3.0 * k + noise(rng));
            auto o = feed(c, d);
            if (std::abs(o.AltDiff - d.AltDiff) < 0.01f) ++passed;
            if (k % 15 == 0) std::printf("  sample %3d  input=%8.2f m  cleaned=%8.2f m\n", 20 + k, d.AltDiff, o.AltDiff);
        }
        std::printf("  -> samples passed unchanged during ascent: %d / 120\n", passed);
    }

    std::printf("\n=== E1b: same ascent but pad values exactly constant (sd=0 -> filter disabled) ===\n");
    {
        DataCleaner c;
        for (int i = 0; i < 20; ++i) { auto d = base(i); d.AltDiff = 0.0f; feed(c, d); }
        int passed = 0;
        for (int k = 1; k <= 120; ++k) {
            auto d = base(20 + k); d.AltDiff = float(3.0 * k);
            auto o = feed(c, d);
            if (std::abs(o.AltDiff - d.AltDiff) < 0.01f) ++passed;
            if (k % 30 == 0) std::printf("  sample %3d  input=%8.2f m  cleaned=%8.2f m\n", 20 + k, d.AltDiff, o.AltDiff);
        }
        std::printf("  -> samples passed unchanged during ascent: %d / 120\n", passed);
    }

    std::printf("\n=== E2: Yaw crossing 360 -> 0 (+2 deg/sample) ===\n");
    {
        DataCleaner c;
        float yaw = 250.0f;
        for (int i = 0; i < 80; ++i) {
            auto d = base(i); d.Yaw = yaw;
            auto o = feed(c, d);
            if (i >= 50 && i <= 66 && i % 2 == 0) std::printf("  sample %2d  input=%7.2f  cleaned=%7.2f\n", i, d.Yaw, o.Yaw);
            yaw += 2.0f; if (yaw >= 360.0f) yaw -= 360.0f;
        }
    }

    std::printf("\n=== E3: legitimate servo command of 0 deg ===\n");
    {
        DataCleaner c;
        auto d = base(0); d.Servo1 = 0.0f; d.Servo2 = 180.0f;
        auto o = feed(c, d);
        std::printf("  Servo1 input=%.1f cleaned=%.1f | Servo2 input=%.1f cleaned=%.1f\n", d.Servo1, o.Servo1, d.Servo2, o.Servo2);
    }

    std::printf("\n=== E4: out-of-range latitude/longitude/satellites/pressure on first sample ===\n");
    {
        DataCleaner c;
        auto d = base(0); d.latitude = 95.0; d.longitude = 200.0; d.satellites = 0; d.hdop = 0.0f; d.pressure = 0.0f;
        auto o = feed(c, d);
        std::printf("  lat %.4f -> %.4f | lon %.4f -> %.4f | sats %d -> %d | hdop %.2f -> %.2f | press %.2f -> %.2f\n",
                    d.latitude, o.latitude, d.longitude, o.longitude, d.satellites, o.satellites, d.hdop, o.hdop, d.pressure, o.pressure);
        std::printf("  (no quality flag is attached to the corrected record)\n");
    }

    std::printf("\n=== E5: precision written to the per-session CLEAN file (the file 'Ver antiguos' replays) ===\n");
    {
        DataCleaner c;
        auto d = base(0);
        feed(c, d);
        c.reset();  // closes/flushes the session stream
        auto f = newestSessionFile();
        std::printf("  input lat=%.8f lon=%.8f\n", d.latitude, d.longitude);
        std::printf("  file: %s\n  last line: %s\n", f.filename().string().c_str(), lastLineOf(f).c_str());
    }

    std::printf("\n=== E6: precision written by FileHelper::appendRawData (raw_telemetry.csv) ===\n");
    {
        fs::create_directories("../Source_Py");
        auto d = base(0);
        FileHelper::appendRawData("../Source_Py/raw_telemetry.csv", d);
        FileHelper::appendCleanData("../Source_Py/processed_telemetry.csv", {d});
        std::printf("  input lat=%.8f lon=%.8f\n", d.latitude, d.longitude);
        std::printf("  raw line:       %s\n", lastLineOf("../Source_Py/raw_telemetry.csv").c_str());
        std::printf("  processed line: %s\n", lastLineOf("../Source_Py/processed_telemetry.csv").c_str());
        std::ifstream pf("../Source_Py/processed_telemetry.csv"); std::string first; std::getline(pf, first);
        std::printf("  processed_telemetry.csv first line (header?): %s\n", first.c_str());
    }

    std::printf("\n=== E7: SensorData::deserialize with a corrupted field ===\n");
    {
        auto s = SensorData::deserialize("4.6X83,-74.064,2026-11-20,15:00:00,1.0,9,0.9,1,2,3,45,45,45,45,10.5");
        std::printf("  latitude parsed as %.6f (silently, no error)\n", s.latitude);
        auto t = SensorData::deserialize("4.6283,-74.064,2026-11-20");
        std::printf("  3-field line -> lat=%.4f lon=%.4f (record still produced)\n", t.latitude, t.longitude);
    }

    std::printf("\n=== P1: per-sample synchronous persistence + cleaning cost (GUI thread in production) ===\n");
    {
        DataCleaner c;
        const int N = 3000;
        auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < N; ++i) {
            auto d = base(i); d.AltDiff = float(noise(rng));
            FileHelper::appendRawData("../Source_Py/raw_telemetry.csv", d);
            auto o = feed(c, d);
            FileHelper::appendCleanData("../Source_Py/processed_telemetry.csv", {o});
        }
        auto t1 = std::chrono::steady_clock::now();
        double us = std::chrono::duration<double, std::micro>(t1 - t0).count() / N;
        std::printf("  N=%d samples, mean=%.1f us/sample (append raw + clean + append processed + session write)\n", N, us);
        c.reset();
    }

    std::printf("\n=== P1b: breakdown of the per-sample cost ===\n");
    {
        const int N = 1000;
        auto time_it = [&](const char* label, auto&& fn) {
            auto t0 = std::chrono::steady_clock::now();
            for (int i = 0; i < N; ++i) fn(i);
            auto t1 = std::chrono::steady_clock::now();
            std::printf("  %-48s %8.1f us/sample\n", label, std::chrono::duration<double, std::micro>(t1 - t0).count() / N);
        };
        time_it("FileHelper::appendRawData (open/check/append/close)", [&](int i) { FileHelper::appendRawData("../Source_Py/raw_b.csv", base(i)); });
        time_it("FileHelper::appendCleanData (open/append/close)", [&](int i) { FileHelper::appendCleanData("../Source_Py/proc_b.csv", {base(i)}); });
        DataCleaner c;
        time_it("DataCleaner::clean (validate+3sigma+session write)", [&](int i) { auto d = base(i); d.AltDiff = float(noise(rng)); feed(c, d); });
        c.reset();
    }

    std::printf("\n=== P2: Graph3DWindow per-sample rebuild of the whole scatter array (data copy only) ===\n");
    {
        for (int n : {1000, 10000, 36000}) {
            QVector<QVector3D> hist; hist.reserve(n);
            for (int i = 0; i < n; ++i) hist.append(QVector3D(float(-74.0 + i * 1e-6), float(i), float(4.6 + i * 1e-6)));
            const int reps = 50;
            auto t0 = std::chrono::steady_clock::now();
            for (int r = 0; r < reps; ++r) {
                auto* arr = new QScatterDataArray();
                arr->resize(hist.size());
                for (int i = 0; i < hist.size(); ++i) (*arr)[i].setPosition(hist[i]);
                delete arr;
            }
            auto t1 = std::chrono::steady_clock::now();
            double ms = std::chrono::duration<double, std::milli>(t1 - t0).count() / reps;
            std::printf("  history=%6d points -> %.3f ms per incoming sample (copy only, before GPU upload)\n", n, ms);
        }
    }
    return 0;
}
