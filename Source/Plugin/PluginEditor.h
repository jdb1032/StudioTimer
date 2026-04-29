#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "TimerEngine.h"

// Forward declarations
class TimerDisplay;
class StatusIndicator;
class SettingsPanel;

/**
 * PluginEditor
 * ------------
 * Main plugin window.  Drives the entire UI + timer tick via a single
 * JUCE Timer running at 20 Hz.
 *
 * Layout (600 x 340 px):
 *   ┌─────────────────────────────────────────┐
 *   │  [StudioTimer]              [●] Active  │  ← header / status
 *   │                                         │
 *   │         00:00:00  (active)              │  ← TimerDisplay
 *   │         00:00:00  (total)               │
 *   │                                         │
 *   │   [Start]  [Stop]  [Reset]              │  ← transport controls
 *   │                                         │
 *   │   ─────────── Settings ────────────     │  ← SettingsPanel (collapsible)
 *   │   Idle timeout: [120] s                 │
 *   │   [✓] Pause when DAW loses focus        │
 *   │   Tag: [Mixing ▼]                       │
 *   │   [Export CSV]  [Export JSON]           │
 *   └─────────────────────────────────────────┘
 */
class PluginEditor final
    : public juce::AudioProcessorEditor
    , private juce::Timer
{
public:
    explicit PluginEditor(PluginProcessor& processor);
    ~PluginEditor() override;

    // ---- Component overrides --------------------------------------------
    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    // ---- Timer (20 Hz UI tick) ------------------------------------------
    void timerCallback() override;

    // ---- UI helpers -----------------------------------------------------
    void updateTimerDisplay(const TimerEngine::Snapshot& snap);
    void updateStatusBadge(const TimerEngine::Snapshot& snap);
    void handleExport(bool csv);
    void setupControls();

    // ---- Focus tracking (OS-level) --------------------------------------
    class FocusListener;
    std::unique_ptr<FocusListener> m_focusListener;

    // ---- Data members ---------------------------------------------------
    PluginProcessor& m_processor;

    // Header
    juce::Label m_titleLabel;

    // Timer display
    juce::Label m_activeTimeLabel;   ///< Large "HH:MM:SS" for active time
    juce::Label m_totalTimeLabel;    ///< Smaller "HH:MM:SS" for total time
    juce::Label m_activeCaption;
    juce::Label m_totalCaption;

    // Status badge
    juce::Label m_statusLabel;       ///< "● Active" / "◌ Idle" / "‖ Paused"

    // Controls
    juce::TextButton m_startBtn  { "Start" };
    juce::TextButton m_stopBtn   { "Stop"  };
    juce::TextButton m_resetBtn  { "Reset" };

    // Settings
    juce::Label       m_idleLabel    { {}, "Idle timeout (s):" };
    juce::TextEditor  m_idleEditor;
    juce::ToggleButton m_focusToggle { "Pause when DAW loses focus" };
    juce::ComboBox    m_tagCombo;
    juce::Label       m_tagLabel     { {}, "Session tag:" };

    // Export
    juce::TextButton m_exportCSV    { "Export CSV"  };
    juce::TextButton m_exportJSON   { "Export JSON" };

    // Secondary instance notice
    juce::Label m_secondaryNotice;

    // Heartbeat counter for persistence
    int m_tickCount { 0 };

    // ---- Colours -------------------------------------------------------
    static constexpr juce::uint32 kBgColour      = 0xFF1A1A2E;
    static constexpr juce::uint32 kPanelColour   = 0xFF16213E;
    static constexpr juce::uint32 kAccentActive  = 0xFF4FFFB0;
    static constexpr juce::uint32 kAccentIdle    = 0xFFFF6B6B;
    static constexpr juce::uint32 kAccentPaused  = 0xFFFFC947;
    static constexpr juce::uint32 kTextColour    = 0xFFE0E0E0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PluginEditor)
};
