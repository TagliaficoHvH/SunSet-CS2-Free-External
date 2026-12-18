#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>
#include <mutex>
#include <atomic>

namespace GameEvents {

    // Hit event data structure
    struct HitEvent {
        int attackerUserId;      // User ID of attacker
        int victimUserId;        // User ID of victim  
        int damage;              // Damage amount
        int hitgroup;            // Hit group (1 = head, etc.)
        bool headshot;           // Was it a headshot
        bool kill;               // Was it a kill
        std::string weapon;      // Weapon name
        uint64_t timestamp;      // Event timestamp
    };

    // Event callback type
    using HitEventCallback = std::function<void(const HitEvent&)>;

    // Game event manager class
    class GameEventManager {
    public:
        static GameEventManager& GetInstance();

        // Initialize the game event system
        bool Initialize(uintptr_t clientBase);

        // Shutdown the game event system
        void Shutdown();

        // Register callback for hit events
        void RegisterHitCallback(HitEventCallback callback);

        // Unregister all callbacks
        void ClearCallbacks();

        // Process pending events (call from main thread)
        void ProcessEvents();

        // Check if system is using game events (vs fallback)
        bool IsUsingGameEvents() const { return m_usingGameEvents; }

        // Force fallback to health polling
        void ForceFallback();

    private:
        GameEventManager();
        ~GameEventManager();

        // Thread-safe event queue
        void QueueEvent(const HitEvent& event);

        // Pattern scanning for game event manager
        bool FindGameEventManager(uintptr_t clientBase);

        // Hook game event system
        bool HookGameEvents();

        // Unhook game event system
        void UnhookGameEvents();

        // Background thread for event processing
        static void EventThread(GameEventManager* manager);

        std::vector<HitEventCallback> m_callbacks;
        std::vector<HitEvent> m_eventQueue;
        std::mutex m_queueMutex;
        std::mutex m_callbackMutex;

        std::atomic<bool> m_running;
        std::atomic<bool> m_usingGameEvents;
        std::atomic<bool> m_forceFallback;

        uintptr_t m_clientBase;
        uintptr_t m_gameEventManager;
        
        // Thread handle
        void* m_eventThread;
    };

    // Convenience function to get hit events
    void RegisterHitCallback(HitEventCallback callback);
    void ProcessHitEvents();
    bool IsGameEventSystemActive();
}