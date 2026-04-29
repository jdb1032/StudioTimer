#pragma once

#include <JuceHeader.h>
#include "TimerEngine.h"
#include "ActivityDetector.h"
#include "SessionLogger.h"
#include "ExportManager.h"
#include "PersistenceManager.h"
#include "MultiInstanceGuard.h"

/**
 * PluginProcessor
 * ---------------
 * The audio processor is intentionally thin:
 *   1. Pass audio through unchanged (zero DSP).
 *   2. Query AudioPlayHead on every processBlock() call for transport state.
 *   3. Signal the ActivityDetector (lock-free) with the result.
 *   4. Expose core subsystems to the editor via accessors.
 *
 * All timing and session logic lives in the Core layer.
 */
class PluginProcessor final : public juce::AudioProcessor
{
public:
    PluginProcessor();
    ~PluginProcessor() override;

    // ---- AudioProcessor overrides ----------------------------------------
    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;

    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Studio Timer"; }
    bool   acceptsMidi()  const override { return false; }
    bool   producesMidi() const override { return false; }
    bool   isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int  getNumPrograms()                          override { return 1; }
    int  getCurrentProgram()                       override { return 0; }
    void setCurrentProgram(int)                    override {}
    const juce::String getProgramName(int)         override { return "Default"; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    // ---- Accessors for the editor ----------------------------------------
    TimerEngine&        getTimerEngine()        { return m_timerEngine; }
    ActivityDetector&   getActivityDetector()   { return m_activityDetector; }
    SessionLogger&      getSessionLogger()      { return m_sessionLogger; }
    ExportManager&      getExportManager()      { return m_exportManager; }
    PersistenceManager& getPersistenceManager() { return m_persistenceManager; }
    MultiInstanceGuard& getMultiInstanceGuard() { return m_instanceGuard; }

    bool isPrimaryInstance() const { return m_instanceGuard.isPrimary(); }

private:
    // Core subsystems
    TimerEngine        m_timerEngine;
    ActivityDetector   m_activityDetector;
    SessionLogger      m_sessionLogger;
    ExportManager      m_exportManager;
    PersistenceManager m_persistenceManager;
    MultiInstanceGuard m_instanceGuard;

    // processBlock() helper – no locks, no allocations
    void updateActivityFromPlayHead();

    // Heartbeat counter (increments each processBlock; used for idle detection)
    std::atomic<uint64_t> m_processBlockCount { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PluginProcessor)
};
