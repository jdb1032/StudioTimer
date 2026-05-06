#include "PluginProcessor.h"
#include "PluginEditor.h"

// ============================================================
//  Constructor / Destructor
// ============================================================

PluginProcessor::PluginProcessor()
    : AudioProcessor(BusesProperties()
        .withInput ("Input",  juce::AudioChannelSet::stereo(), true)
        .withOutput("Output", juce::AudioChannelSet::stereo(), true))
{
    // ---- Multi-instance guard ------------------------------------------
    // If this is not the primary instance, we silently let the editor show
    // a message and skip all timer operations.
    m_instanceGuard.tryBecomePrimary();

    // ---- Persistence: find a suitable state directory ------------------
    auto appDataDir = juce::File::getSpecialLocation(
                          juce::File::userApplicationDataDirectory)
                      .getChildFile("StudioTimer");
    appDataDir.createDirectory();

    m_persistenceManager.setStateDirectory(appDataDir.getFullPathName().toStdString());

    // ---- Session log file ----------------------------------------------
    auto logFile = appDataDir.getChildFile("sessions.jsonl");
    m_sessionLogger.setLogFilePath(logFile.getFullPathName().toStdString());
    m_sessionLogger.loadFromDisk(logFile.getFullPathName().toStdString());

    // ---- Restore from crash if needed ----------------------------------
    if (auto saved = m_persistenceManager.tryRestoreState())
    {
        // A previous session was interrupted – restore accumulated time
        m_timerEngine.adjustActiveTimeMs(saved->activeMs);
        // The editor will show a "Session recovered" notification
        // (we don't automatically restart; require user confirmation)
    }

    // ---- Activity detector: default config ----------------------------
    ActivityDetector::Config cfg;
    cfg.idleThresholdSeconds = 120;
    cfg.focusTrackingEnabled = false;
    m_activityDetector.setConfig(cfg);

    // Wire activity detector transitions to timer engine
    m_activityDetector.setStatusChangeCallback(
        [this](ActivityDetector::ActivityStatus status) {
            if (status == ActivityDetector::ActivityStatus::Active)
                m_timerEngine.signalActivity();
            else
                m_timerEngine.signalIdle();
        });
}

PluginProcessor::~PluginProcessor()
{
    // On clean shutdown, finalise any running session and clear heartbeat
    auto snap = m_timerEngine.snapshot();
    if (snap.state != TimerEngine::State::Stopped && m_instanceGuard.isPrimary())
    {
        m_timerEngine.stop();
        m_sessionLogger.endSession(snap.totalMs, snap.activeMs);
    }
    m_persistenceManager.clearHeartbeat();
}

// ============================================================
//  AudioProcessor overrides
// ============================================================

void PluginProcessor::prepareToPlay(double /*sampleRate*/, int /*samplesPerBlock*/)
{
    // No DSP initialisation needed
}

void PluginProcessor::releaseResources()
{
    // Nothing to tear down
}

bool PluginProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    // Accept any layout – we pass through unchanged
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
     && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    return layouts.getMainOutputChannelSet() == layouts.getMainInputChannelSet();
}

void PluginProcessor::processBlock(juce::AudioBuffer<float>& buffer,
                                    juce::MidiBuffer& /*midiMessages*/)
{
    juce::ScopedNoDenormals noDenormals;

    // ---- Zero DSP: copy input → output ---------------------------------
    // (In a typical FX chain the host already does this, but we do it
    //  explicitly to be safe with differing in/out channel counts.)
    auto totalNumInputChannels  = getTotalNumInputChannels();
    auto totalNumOutputChannels = getTotalNumOutputChannels();

    for (int ch = totalNumInputChannels; ch < totalNumOutputChannels; ++ch)
        buffer.clear(ch, 0, buffer.getNumSamples());

    // ---- Activity detection (lock-free) --------------------------------
    if (m_instanceGuard.isPrimary())
        updateActivityFromPlayHead();

    m_processBlockCount.fetch_add(1, std::memory_order_relaxed);
}

void PluginProcessor::updateActivityFromPlayHead()
{
    auto* playHead = getPlayHead();
    if (!playHead) return;

    juce::AudioPlayHead::CurrentPositionInfo pos;
    if (!playHead->getCurrentPosition(pos)) return;

    m_activityDetector.onAudioProcessed(pos.isPlaying, pos.isRecording);
}

// ============================================================
//  State persistence (DAW project save/load)
// ============================================================

void PluginProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto cfg = m_activityDetector.getConfig();
    auto snap = m_timerEngine.snapshot();
    // We store plugin SETTINGS (not the live session – that's in the heartbeat)
    std::string serialised = PersistenceManager::serialiseSettings(
        cfg.idleThresholdSeconds,
        cfg.focusTrackingEnabled,
        m_sessionLogger.currentSession()
            .value_or(SessionRecord{}).tag);

    destData.setSize(serialised.size(), false);
    destData.copyFrom(serialised.data(), 0, serialised.size());
}

void PluginProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::string raw(static_cast<const char*>(data),
                    static_cast<std::size_t>(sizeInBytes));

    int  idleThresh    = 120;
    bool focusTracking = false;
    std::string tag;

    if (PersistenceManager::deserialiseSettings(raw, idleThresh, focusTracking, tag))
    {
        m_timerEngine.setIdleThresholdSeconds(idleThresh);
        m_timerEngine.setFocusTrackingEnabled(focusTracking);

        ActivityDetector::Config cfg = m_activityDetector.getConfig();
        cfg.idleThresholdSeconds  = idleThresh;
        cfg.focusTrackingEnabled  = focusTracking;
        m_activityDetector.setConfig(cfg);

        m_sessionLogger.setTag(tag);
    }
}

// ============================================================
//  Factory function (required by JUCE)
// ============================================================

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PluginProcessor();
}

// ============================================================
//  Editor factory
// ============================================================

juce::AudioProcessorEditor* PluginProcessor::createEditor()
{
    return new PluginEditor(*this);
}
