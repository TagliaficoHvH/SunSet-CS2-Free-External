#include "DiscordRPC.h"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <algorithm>

#define NOMINMAX
#include <Windows.h>

#include "../../../cs/json.hpp"

using json = nlohmann::json;

namespace {

constexpr int OP_HANDSHAKE = 0;
constexpr int OP_FRAME     = 1;
constexpr int OP_CLOSE     = 2;
constexpr int OP_PING      = 3;
constexpr int OP_PONG      = 4;

enum class RpcState {
    Disconnected,
    Connecting,
    Connected
};

struct PipeClient {
    HANDLE pipe = INVALID_HANDLE_VALUE;
    std::mutex writeMutex;
    std::atomic<RpcState> state{RpcState::Disconnected};
    std::atomic<bool> readerRunning{false};
    std::thread readerThread;

    static std::string GenNonce() {
        char buf[48];
        std::snprintf(buf, sizeof(buf), "%llu-%lu",
            static_cast<unsigned long long>(GetTickCount64()),
            GetCurrentThreadId());
        return buf;
    }

    void Close() {
        readerRunning = false;
        if (readerThread.joinable())
            readerThread.join();

        std::lock_guard<std::mutex> lock(writeMutex);
        if (pipe != INVALID_HANDLE_VALUE) {
            CloseHandle(pipe);
            pipe = INVALID_HANDLE_VALUE;
        }
        state = RpcState::Disconnected;
    }

    bool OpenPipe(int index) {
        char name[64];
        std::snprintf(name, sizeof(name), "\\\\.\\pipe\\discord-ipc-%d", index);

        HANDLE h = CreateFileA(
            name,
            GENERIC_READ | GENERIC_WRITE,
            0,
            nullptr,
            OPEN_EXISTING,
            0,
            nullptr);
        if (h == INVALID_HANDLE_VALUE)
            return false;

        DWORD mode = PIPE_READMODE_BYTE | PIPE_WAIT;
        if (!SetNamedPipeHandleState(h, &mode, nullptr, nullptr)) {
            CloseHandle(h);
            return false;
        }

        pipe = h;
        return true;
    }

    bool Connect() {
        Close();
        for (int i = 0; i < 10; ++i) {
            if (OpenPipe(i))
                return true;
        }
        return false;
    }

    bool WriteFrameUnlocked(int op, const std::string& payload) {
        if (pipe == INVALID_HANDLE_VALUE) return false;

        const uint32_t opcode = static_cast<uint32_t>(op);
        const uint32_t length = static_cast<uint32_t>(payload.size());

        std::vector<uint8_t> buf(8 + payload.size());
        std::memcpy(buf.data(), &opcode, 4);
        std::memcpy(buf.data() + 4, &length, 4);
        if (length) std::memcpy(buf.data() + 8, payload.data(), payload.size());

        DWORD written = 0;
        if (!WriteFile(pipe, buf.data(), static_cast<DWORD>(buf.size()), &written, nullptr) ||
            written != buf.size())
        {
            return false;
        }
        return true;
    }

    bool WriteFrame(int op, const std::string& payload) {
        std::lock_guard<std::mutex> lock(writeMutex);
        return WriteFrameUnlocked(op, payload);
    }

    bool ReadFrameUnlocked(int& outOp, std::string& outPayload) {
        if (pipe == INVALID_HANDLE_VALUE) return false;

        uint8_t header[8]{};
        DWORD readN = 0;
        if (!ReadFile(pipe, header, 8, &readN, nullptr) || readN != 8)
            return false;

        uint32_t opcode = 0, length = 0;
        std::memcpy(&opcode, header, 4);
        std::memcpy(&length, header + 4, 4);
        outOp = static_cast<int>(opcode);
        outPayload.assign(length, '\0');

        if (length) {
            DWORD got = 0;
            if (!ReadFile(pipe, outPayload.data(), length, &got, nullptr) || got != length)
                return false;
        }
        return true;
    }

    void ReaderLoop() {
        while (readerRunning.load()) {
            int op = -1;
            std::string payload;

            {
                std::lock_guard<std::mutex> lock(writeMutex);
                if (pipe == INVALID_HANDLE_VALUE) break;
                if (!ReadFrameUnlocked(op, payload)) {
                    state = RpcState::Disconnected;
                    break;
                }
            }

            if (op == OP_PING) {
                std::lock_guard<std::mutex> lock(writeMutex);
                WriteFrameUnlocked(OP_PONG, payload);
                continue;
            }

            if (op == OP_CLOSE) {
                state = RpcState::Disconnected;
                break;
            }

            if (op == OP_FRAME) {
                try {
                    json j = json::parse(payload);
                    if (j.contains("evt") && j["evt"].is_string()) {
                        const std::string evt = j["evt"].get<std::string>();
                        if (evt == "READY" && state == RpcState::Connecting)
                            state = RpcState::Connected;
                        else if (evt == "ERROR")
                            state = RpcState::Disconnected;
                    }
                } catch (...) {}
            }
        }

        readerRunning = false;
    }

    void StartReader() {
        if (readerRunning.load()) return;
        readerRunning = true;
        readerThread = std::thread([this] { ReaderLoop(); });
    }

    bool Handshake(const char* clientId) {
        state = RpcState::Connecting;

        json hs = { {"v", 1}, {"client_id", clientId} };
        if (!WriteFrame(OP_HANDSHAKE, hs.dump()))
            return false;

        StartReader();

        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        while (std::chrono::steady_clock::now() < deadline) {
            if (state == RpcState::Connected)
                return true;
            if (state == RpcState::Disconnected)
                return false;
            std::this_thread::sleep_for(std::chrono::milliseconds(25));
        }
        return false;
    }

    bool ClearPresence() {
        if (state != RpcState::Connected) return false;

        json payload = {
            {"cmd", "SET_ACTIVITY"},
            {"args", {
                {"pid", static_cast<int>(GetCurrentProcessId())},
                {"activity", nullptr},
            }},
            {"nonce", GenNonce()},
        };
        return WriteFrame(OP_FRAME, payload.dump());
    }

    bool SendClose() {
        json closePayload = { {"v", 1}, {"client_id", ""} };
        WriteFrame(OP_CLOSE, closePayload.dump());
        return true;
    }

    bool SetActivity(const json& activity) {
        if (state != RpcState::Connected) return false;

        json payload = {
            {"cmd", "SET_ACTIVITY"},
            {"args", {
                {"pid", static_cast<int>(GetCurrentProcessId())},
                {"activity", activity},
            }},
            {"nonce", GenNonce()},
        };
        return WriteFrame(OP_FRAME, payload.dump());
    }
};

bool ValidClientId(const char* id) {
    if (!id || !id[0]) return false;

    const size_t len = std::strlen(id);
    if (len < 18) return false;

    for (size_t i = 0; i < len; ++i) {
        if (id[i] < '0' || id[i] > '9')
            return false;
    }

    return true;
}

json BuildActivity(const AppSettings::DiscordRPC& d, int64_t startTimestamp) {
    json activity = {
        {"type", 0},
        {"details", std::string(d.details)},
        {"assets", json::object()},
    };

    if (d.largeImage[0])
        activity["assets"]["large_image"] = std::string(d.largeImage);
    if (d.largeText[0])
        activity["assets"]["large_text"] = std::string(d.largeText);
    if (d.smallImage[0])
        activity["assets"]["small_image"] = std::string(d.smallImage);
    if (d.smallText[0])
        activity["assets"]["small_text"] = std::string(d.smallText);

    if (d.showState && d.state[0])
        activity["state"] = std::string(d.state);
    if (d.showElapsed)
        activity["timestamps"] = json::object({ {"start", startTimestamp} });

    return activity;
}

} // namespace

namespace DiscordRPC {

void Run() {
    using namespace std::chrono_literals;

    PipeClient client;
    int64_t startTimestamp = static_cast<int64_t>(std::time(nullptr));

    std::string lastClientId, lastDetails, lastState;
    std::string lastLargeImg, lastLargeTxt, lastSmallImg, lastSmallTxt;
    bool lastEnabled = false;
    bool lastShowElapsed = true;
    bool lastShowState = true;

    int reconnectDelaySeconds = 1;
    constexpr int MAX_RECONNECT_DELAY_SECONDS = 60;
    constexpr auto PRESENCE_REFRESH_INTERVAL = 15s;
    auto lastPresenceUpdate = std::chrono::steady_clock::now() - PRESENCE_REFRESH_INTERVAL;

    while (true) {
        auto& d = g_Settings.discord;

        // If disabled or invalid config, close connection and wait.
        if (!d.enabled || !ValidClientId(d.clientId)) {
            if (client.state != RpcState::Disconnected) {
                if (client.state == RpcState::Connected) {
                    client.ClearPresence();
                    client.SendClose();
                }
                client.Close();
            }
            lastEnabled = false;
            reconnectDelaySeconds = 1;
            std::this_thread::sleep_for(500ms);
            continue;
        }

        // Connect if we are not connected.
        if (client.state == RpcState::Disconnected) {
            if (!client.Connect() || !client.Handshake(d.clientId)) {
                client.Close();
                std::this_thread::sleep_for(std::chrono::seconds(reconnectDelaySeconds));
                reconnectDelaySeconds = (std::min)(reconnectDelaySeconds * 2, MAX_RECONNECT_DELAY_SECONDS);
                continue;
            }

            // Connected successfully: reset backoff and cached state so we push a fresh presence.
            reconnectDelaySeconds = 1;
            lastClientId.clear();
            lastDetails.clear();
            lastState.clear();
            lastLargeImg.clear();
            lastLargeTxt.clear();
            lastSmallImg.clear();
            lastSmallTxt.clear();
            startTimestamp = static_cast<int64_t>(std::time(nullptr));
        }

        const std::string currentClientId = d.clientId;
        const bool changed =
            !lastEnabled ||
            currentClientId != lastClientId ||
            std::string(d.details)     != lastDetails  ||
            std::string(d.state)       != lastState    ||
            std::string(d.largeImage)  != lastLargeImg ||
            std::string(d.largeText)   != lastLargeTxt ||
            std::string(d.smallImage)  != lastSmallImg ||
            std::string(d.smallText)   != lastSmallTxt ||
            d.showElapsed != lastShowElapsed ||
            d.showState   != lastShowState;

        const auto now = std::chrono::steady_clock::now();
        const bool shouldRefresh = changed || (now - lastPresenceUpdate >= PRESENCE_REFRESH_INTERVAL);

        if (shouldRefresh && client.state == RpcState::Connected) {
            const json activity = BuildActivity(d, startTimestamp);
            if (!client.SetActivity(activity)) {
                client.Close();
                continue;
            }

            lastClientId    = currentClientId;
            lastDetails     = d.details;
            lastState       = d.state;
            lastLargeImg    = d.largeImage;
            lastLargeTxt    = d.largeText;
            lastSmallImg    = d.smallImage;
            lastSmallTxt    = d.smallText;
            lastShowElapsed = d.showElapsed;
            lastShowState   = d.showState;
            lastEnabled     = true;
            lastPresenceUpdate = now;
        }

        // Client ID changed while connected? Disconnect and reconnect with the new one.
        if (client.state == RpcState::Connected && currentClientId != lastClientId && lastEnabled) {
            client.SendClose();
            client.Close();
            continue;
        }

        std::this_thread::sleep_for(1s);
    }
}

} // namespace DiscordRPC
