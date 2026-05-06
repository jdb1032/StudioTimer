#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "TimerEngine.h"

/**
 * PluginEditor  (v1.2)
 * --------------------
 *
 * Fixes applied
 * =============
 * Fix 1 – Stop / Log Entry ambiguity
 *   The secondary transport button is relabelled dynamically:
 *     Active state  → "Log Entry"  (segments & logs, timer resets and restarts)
 *     Idle/Running  → "Stop"       (freezes timer and logs)
 *     Stopped       → disabled
 *
 * Fix 2 – Button enable / disable
 *   Start    : disabled while timer is Running.
 *   Stop/Log : disabled while timer is Stopped.
 *   Reset    : always enabled when a session exists or timer ran.
 *
 * Fix 3 – Flash feedback
 *   Green pulse on Start and Log Entry.
 *   Red pulse on Stop.
 *   Implemented as a frame counter that tints the active time label.
 *
 * Fix 4 – Idle threshold real-time commit
 *   TextEditor uses onTextChange + debounce so the value is applied
 *   as soon as the user finishes typing, without requiring Enter.
 *
 * Fix 5 – OS focus detection
 *   juce::Process::isForegroundProcess() polled every tick.
 *   componentVisibilityChanged is NOT an OS-focus event and is removed.
 *
 * UX improvements
 * ===============
 * - Settings hidden behind a gear (⚙) button; window resizes on toggle.
 * - Transient notification toast appears after every logged entry.
 * - "Clear All Data" control with confirmation dialog.
 * - Storage path shown in settings panel.
 */
class PluginEditor final
    : public juce::AudioProcessorEditor
    , private juce::Timer
{
public:
    explicit PluginEditor(PluginProcessor& processor);
    ~PluginEditor() override;

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    // ---- 20 Hz tick -------------------------------------------------------
    void timerCallback() override;

    // ---- Initial wiring ---------------------------------------------------
    void setupControls();
    void styleBtn(juce::TextButton& b, juce::Colour textCol, bool filled = false);

    // ---- Button actions ---------------------------------------------------
    void onStartPressed();
    void onStopOrLogPressed();   ///< "Log Entry" when Active, "Stop" when Idle
    void onResetPressed();

    // ---- Per-tick helpers -------------------------------------------------
    void updateTimerDisplay(const TimerEngine::Snapshot& snap);
    void updateStatusBadge(const TimerEngine::Snapshot& snap);
    void updateButtonStates(const TimerEngine::Snapshot& snap);
    void tickFlash();
    void tickNotification();
    void pollOsFocus();          ///< Fix 5 – foreground process poll

    // ---- Flash system (Fix 3) ---------------------------------------------
    void triggerFlash(juce::Colour col);

    // ---- Toast notification -----------------------------------------------
    void showNotification(const juce::String& msg);

    // ---- Settings panel ---------------------------------------------------
    void toggleSettings();
    void commitIdleThreshold();  ///< Fix 4 – apply text editor value immediately
    void handleExport(bool csv);
    void handleClearData();

    // =======================================================================
    PluginProcessor& m_processor;

    // -- Header row
    juce::Label      m_titleLabel;
    juce::Label      m_statusLabel;
    juce::TextButton m_gearBtn{ "" };   // ⚙ set in setupControls

    // -- Timer display
    juce::Label m_activeTimeLabel;
    juce::Label m_activeCaption;
    juce::Label m_totalTimeLabel;
    juce::Label m_totalCaption;

    // -- Toast notification
    juce::Label m_toastLabel;

    // -- Transport controls
    juce::TextButton m_startBtn{ "Start" };
    juce::TextButton m_stopLogBtn{ "Stop" };   ///< label changes dynamically
    juce::TextButton m_resetBtn{ "Reset" };

    // -- Settings panel (hidden by default)
    bool m_settingsVisible{ false };

    juce::Label        m_idleLabel{ {}, "Idle timeout (s):" };
    juce::TextEditor   m_idleEditor;
    juce::ToggleButton m_focusToggle{ "Pause when DAW loses focus" };

    juce::Label    m_tagLabel{ {}, "Session tag:" };
    juce::ComboBox m_tagCombo;

    juce::TextButton m_exportCSV{ "Export CSV" };
    juce::TextButton m_exportJSON{ "Export JSON" };
    juce::TextButton m_clearBtn{ "Clear All Data" };
    juce::Label      m_storageLabel;

    // -- Secondary instance notice
    juce::Label m_secondaryNotice;

    // -- Flash state (Fix 3)
    juce::Colour m_flashColour{ juce::Colours::transparentBlack };
    int          m_flashFrames{ 0 };
    static constexpr int kFlashDuration = 8;   // 400 ms @ 20 Hz
    static constexpr int kNotificationFrames = 80;  // 4 s   @ 20 Hz

    // -- Toast state
    int m_toastFrames{ 0 };

    // -- Focus polling (Fix 5)
    bool m_wasForeground{ true };

    // -- Heartbeat
    int m_tickCount{ 0 };

    // -- Layout constants
    static constexpr int kW = 600;
    static constexpr int kMainH = 248;
    static constexpr int kSettingsH = 172;

    // -- Colours
    static constexpr juce::uint32 kBgColour = 0xFF1A1A2E;
    static constexpr juce::uint32 kPanelColour = 0xFF16213E;
    static constexpr juce::uint32 kAccentActive = 0xFF4FFFB0;
    static constexpr juce::uint32 kAccentIdle = 0xFFFF6B6B;
    static constexpr juce::uint32 kAccentPaused = 0xFFFFC947;
    static constexpr juce::uint32 kTextColour = 0xFFE0E0E0;
    static constexpr juce::uint32 kDisabledCol = 0xFF3A3A5A;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PluginEditor)
};