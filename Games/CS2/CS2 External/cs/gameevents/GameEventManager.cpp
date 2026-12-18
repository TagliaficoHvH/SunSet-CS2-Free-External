#include "GameEventManager.h"
#include "../memory/memory.h"
#include "../offsets/offsets.h"
#include <thread>
#include <chrono>
#include <cstring>

namespace GameEvents {

    GameEventManager::GameEventManager()
        : m_running(false)
        , m_usingGameEvents(false)
        , m_forceFallback(false)
        , m_clientBase(0)
        , m_gameEventManager(0)
        , m_eventThread(nullptr)
    {
    }

    GameEventManager::~GameEventManager() {
        Shutdown();
    }

    GameEventManager& GameEventManager::GetInstance() {
        static GameEventManager instance;
        return instance;
    }

    bool GameEventManager::Initialize(uintptr_t clientBase) {
        m_clientBase = clientBase;
        
        // Try to find game event manager via pattern scanning
        if (!m_forceFallback && FindGameEventManager(clientBase)) {
            if (HookGameEvents()) {
                m_usingGameEvents = true;
                m_running = true;
                
                // Start event processing thread
                m_eventThread = new std::thread(EventThread, this);
                
                return true;
            }
        }

        // Fallback to health polling approach
        m_usingGameEvents = false;
        m_running = true;
        
        // Start event processing thread for fallback
        m_eventThread = new std::thread(EventThread, this);
        
        return true;
    }

    void GameEventManager::Shutdown() {
        m_running = false;
        
        if (m_eventThread) {
            auto* thread = static_cast<std::thread*>(m_eventThread);
            if (thread->joinable()) {
                thread->join();
            }
            delete thread;
            m_eventThread = nullptr;
        }

        if (m_usingGameEvents) {
            UnhookGameEvents();
        }

        ClearCallbacks();
    }

    void GameEventManager::RegisterHitCallback(HitEventCallback callback) {
        std::lock_guard<std::mutex> lock(m_callbackMutex);
        m_callbacks.push_back(callback);
    }

    void GameEventManager::ClearCallbacks() {
        std::lock_guard<std::mutex> lock(m_callbackMutex);
        m_callbacks.clear();
    }

    void GameEventManager::ProcessEvents() {
        std::vector<HitEvent> eventsToProcess;
        
        {
            std::lock_guard<std::mutex> lock(m_queueMutex);
            eventsToProcess = std::move(m_eventQueue);
            m_eventQueue.clear();
        }

        std::lock_guard<std::mutex> lock(m_callbackMutex);
        for (const auto& event : eventsToProcess) {
            for (auto& callback : m_callbacks) {
                callback(event);
            }
        }
    }

    void GameEventManager::QueueEvent(const HitEvent& event) {
        std::lock_guard<std::mutex> lock(m_queueMutex);
        m_eventQueue.push_back(event);
        
        // Limit queue size to prevent memory issues
        if (m_eventQueue.size() > 100) {
            m_eventQueue.erase(m_eventQueue.begin());
        }
    }

    void GameEventManager::ForceFallback() {
        m_forceFallback = true;
        m_usingGameEvents = false;
    }

    bool GameEventManager::FindGameEventManager(uintptr_t clientBase) {
        // Pattern scanning for game event manager
        // This is a placeholder - actual pattern would need to be researched
        // For now, we'll return false to use fallback approach
        
        // Example pattern (would need to be updated for actual CS2):
        // const uint8_t pattern[] = { 0x48, 0x8B, 0x0D, ?, ?, ?, ?, 0x48, 0x85, 0xC9, 0x74, ? };
        
        return false; // Use fallback for now
    }

    bool GameEventManager::HookGameEvents() {
        // Placeholder for game event hooking
        // This would require external hooking of the game event system
        // For external cheats, this is complex and may not be reliable
        
        return false; // Use fallback for now
    }

    void GameEventManager::UnhookGameEvents() {
        // Placeholder for unhooking
    }

    void GameEventManager::EventThread(GameEventManager* manager) {
        using namespace std::chrono_literals;
        
        while (manager->m_running) {
            if (manager->m_usingGameEvents) {
                // Process game events if hooked
                // This would read from the hooked game event system
                std::this_thread::sleep_for(16ms);
            } else {
                // Fallback: do nothing here, hit detection will use health polling
                // in HitMarkers.cpp
                std::this_thread::sleep_for(100ms);
            }
        }
    }

    // Convenience functions
    void RegisterHitCallback(HitEventCallback callback) {
        GameEventManager::GetInstance().RegisterHitCallback(callback);
    }

    void ProcessHitEvents() {
        GameEventManager::GetInstance().ProcessEvents();
    }

    bool IsGameEventSystemActive() {
        return GameEventManager::GetInstance().IsUsingGameEvents();
    }

}