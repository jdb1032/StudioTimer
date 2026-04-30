#include "PluginEditor.h"

using namespace juce;

// ============================================================
//  Helper
// ============================================================

static String msToHMSStr(int64_t ms)
{
    if (ms < 0) ms = 0;
    int64_t s = ms / 1000;
    int h = static_cast<int>(s / 3600);
    int m = static_cast<int>((s % 3600) / 60);
    int sc = static_cast<int>(s % 60);
    return String::formatted("%02d:%02d:%02d", h, m, sc);
}

// UTF-8 symbol helpers — wrap in String() to resolve overload ambiguity (Fix C2666)
static const String kSymCheck = String(CharPointer_UTF8("\xe2\x9c\x93"));  // ✓
static const String kSymStop = String(CharPointer_UTF8("\xe2\x96\xa0"));  // ■
static const String kSymReset = String(CharPointer_UTF8("\xe2\x9f\xb3"));  // ⟳
static const String kSymActive = String(CharPointer_UTF8("\xe2\x97\x8f")); // ●
static const String kSymIdle = String(CharPointer_UTF8("\xe2\x97\x8c")); // ◌
static const String kSymPause = String(CharPointer_UTF8("\xe2\x80\x96")); // ‖

// ============================================================
//  Constructor / Destructor
// ============================================================

PluginEditor::PluginEditor(PluginProcessor& processor)
    : AudioProcessorEditor(&processor)
    , m_processor(processor)
{
    setSize(kW, kMainH);
    setResizable(false, false);
    setupControls();
    startTimerHz(20);
}

PluginEditor::~PluginEditor()
{
    stopTimer();
}

// ============================================================
//  setupControls
// ============================================================

void PluginEditor::styleBtn(TextButton& b, Colour textCol, bool filled)
{
    b.setColour(TextButton::buttonColourId,
        filled ? textCol.withAlpha(0.12f) : Colour(kPanelColour));
    b.setColour(TextButton::buttonOnColourId,
        filled ? textCol.withAlpha(0.22f) : Colour(kPanelColour).brighter(0.15f));
    b.setColour(TextButton::textColourOffId, textCol);
    b.setColour(TextButton::textColourOnId, textCol.brighter(0.2f));
    addAndMakeVisible(b);
}

void PluginEditor::setupControls()
{
    auto& engine = m_processor.getTimerEngine();
    auto& detector = m_processor.getActivityDetector();
    auto& logger = m_processor.getSessionLogger();

    // ---- Title ------------------------------------------------------------
    m_titleLabel.setText("STUDIO TIMER", dontSendNotification);
    m_titleLabel.setFont(Font("Courier New", 12.0f, Font::bold));
    m_titleLabel.setColour(Label::textColourId, Colour(kTextColour).withAlpha(0.45f));
    m_titleLabel.setJustificationType(Justification::centredLeft);
    addAndMakeVisible(m_titleLabel);

    // ---- Status badge -----------------------------------------------------
    m_statusLabel.setText(kSymStop + " STOPPED", dontSendNotification);
    m_statusLabel.setFont(Font("Courier New", 12.0f, Font::bold));
    m_statusLabel.setJustificationType(Justification::centredRight);
    m_statusLabel.setColour(Label::textColourId, Colour(kTextColour).withAlpha(0.4f));
    addAndMakeVisible(m_statusLabel);

    // ---- Gear button ------------------------------------------------------
    m_gearBtn.setButtonText(String(CharPointer_UTF8("\xe2\x9a\x99"))); // ⚙
    m_gearBtn.setColour(TextButton::buttonColourId, Colour(kPanelColour));
    m_gearBtn.setColour(TextButton::textColourOffId, Colour(kTextColour).withAlpha(0.5f));
    m_gearBtn.setColour(TextButton::textColourOnId, Colour(kTextColour));
    m_gearBtn.setTooltip("Settings");
    m_gearBtn.onClick = [this] { toggleSettings(); };
    addAndMakeVisible(m_gearBtn);

    // ---- Active time display ----------------------------------------------
    m_activeTimeLabel.setText("00:00:00", dontSendNotification);
    m_activeTimeLabel.setFont(Font("Courier New", 54.0f, Font::plain));
    m_activeTimeLabel.setColour(Label::textColourId, Colour(kAccentActive));
    m_activeTimeLabel.setJustificationType(Justification::centred);
    addAndMakeVisible(m_activeTimeLabel);

    m_activeCaption.setText("ACTIVE", dontSendNotification);
    m_activeCaption.setFont(Font("Courier New", 10.0f, Font::plain));
    m_activeCaption.setColour(Label::textColourId, Colour(kTextColour).withAlpha(0.35f));
    m_activeCaption.setJustificationType(Justification::centred);
    addAndMakeVisible(m_activeCaption);

    m_totalTimeLabel.setText("00:00:00", dontSendNotification);
    m_totalTimeLabel.setFont(Font("Courier New", 22.0f, Font::plain));
    m_totalTimeLabel.setColour(Label::textColourId, Colour(kTextColour).withAlpha(0.45f));
    m_totalTimeLabel.setJustificationType(Justification::centred);
    addAndMakeVisible(m_totalTimeLabel);

    m_totalCaption.setText("TOTAL", dontSendNotification);
    m_totalCaption.setFont(Font("Courier New", 10.0f, Font::plain));
    m_totalCaption.setColour(Label::textColourId, Colour(kTextColour).withAlpha(0.35f));
    m_totalCaption.setJustificationType(Justification::centred);
    addAndMakeVisible(m_totalCaption);

    // ---- Toast notification ----------------------------------------------
    m_toastLabel.setText("", dontSendNotification);
    m_toastLabel.setFont(Font("Courier New", 11.0f, Font::plain));
    m_toastLabel.setColour(Label::textColourId, Colour(kAccentActive));
    m_toastLabel.setJustificationType(Justification::centred);
    m_toastLabel.setVisible(false);
    addAndMakeVisible(m_toastLabel);

    // ---- Transport buttons -----------------------------------------------
    styleBtn(m_startBtn, Colour(kAccentActive), true);
    styleBtn(m_stopLogBtn, Colour(kAccentIdle), true);
    styleBtn(m_resetBtn, Colour(kTextColour));

    m_startBtn.onClick = [this] { onStartPressed();     };
    m_stopLogBtn.onClick = [this] { onStopOrLogPressed(); };
    m_resetBtn.onClick = [this] { onResetPressed();     };

    // ---- Settings: Idle timeout ------------------------------------------
    m_idleLabel.setColour(Label::textColourId, Colour(kTextColour).withAlpha(0.7f));
    m_idleLabel.setFont(Font("Courier New", 11.5f, Font::plain));
    addChildComponent(m_idleLabel);

    m_idleEditor.setText(String(engine.getIdleThresholdSeconds()), dontSendNotification);
    m_idleEditor.setInputRestrictions(5, "0123456789");
    m_idleEditor.setFont(Font("Courier New", 12.0f, Font::plain));
    m_idleEditor.setColour(TextEditor::backgroundColourId, Colour(kBgColour));
    m_idleEditor.setColour(TextEditor::textColourId, Colour(kTextColour));
    m_idleEditor.setColour(TextEditor::outlineColourId, Colour(kPanelColour).brighter(0.35f));
    m_idleEditor.setColour(TextEditor::focusedOutlineColourId, Colour(kAccentActive).withAlpha(0.6f));
    // Fix 4: apply on every keystroke — no Enter required
    m_idleEditor.onTextChange = [this] { commitIdleThreshold(); };
    addChildComponent(m_idleEditor);

    // ---- Settings: Focus toggle ------------------------------------------
    // NOTE: ToggleButton has no setFont(); font is inherited from LookAndFeel.
    auto cfg = detector.getConfig();
    m_focusToggle.setToggleState(cfg.focusTrackingEnabled, dontSendNotification);
    m_focusToggle.setColour(ToggleButton::textColourId, Colour(kTextColour).withAlpha(0.7f));
    m_focusToggle.onClick = [this, &engine, &detector] {
        bool enabled = m_focusToggle.getToggleState();
        engine.setFocusTrackingEnabled(enabled);
        auto c = detector.getConfig();
        c.focusTrackingEnabled = enabled;
        detector.setConfig(c);
        };
    addChildComponent(m_focusToggle);

    // ---- Settings: Tag combo ---------------------------------------------
    m_tagLabel.setColour(Label::textColourId, Colour(kTextColour).withAlpha(0.7f));
    m_tagLabel.setFont(Font("Courier New", 11.5f, Font::plain));
    addChildComponent(m_tagLabel);

    m_tagCombo.addItem("Mixing", 1);
    m_tagCombo.addItem("Mastering", 2);
    m_tagCombo.addItem("Recording", 3);
    m_tagCombo.addItem("Editing", 4);
    m_tagCombo.addItem("Composing", 5);
    m_tagCombo.addItem("Other", 6);
    m_tagCombo.setSelectedId(1, dontSendNotification);
    m_tagCombo.setColour(ComboBox::backgroundColourId, Colour(kBgColour));
    m_tagCombo.setColour(ComboBox::textColourId, Colour(kTextColour));
    m_tagCombo.setColour(ComboBox::outlineColourId, Colour(kPanelColour).brighter(0.3f));
    m_tagCombo.onChange = [this, &logger] {
        logger.setTag(m_tagCombo.getText().toStdString());
        };
    addChildComponent(m_tagCombo);

    // ---- Settings: Export -----------------------------------------------
    // NOTE: TextButton has no setFont(); font comes from LookAndFeel.
    styleBtn(m_exportCSV, Colour(kTextColour));
    styleBtn(m_exportJSON, Colour(kTextColour));
    m_exportCSV.onClick = [this] { handleExport(true);  };
    m_exportJSON.onClick = [this] { handleExport(false); };
    m_exportCSV.setVisible(false);
    m_exportJSON.setVisible(false);

    // ---- Settings: Clear data -------------------------------------------
    m_clearBtn.setColour(TextButton::buttonColourId, Colour(kPanelColour));
    m_clearBtn.setColour(TextButton::textColourOffId, Colour(kAccentIdle));
    m_clearBtn.onClick = [this] { handleClearData(); };
    addChildComponent(m_clearBtn);

    // ---- Settings: Storage path -----------------------------------------
    m_storageLabel.setText("Data: " + String(logger.getLogFilePath()),
        dontSendNotification);
    m_storageLabel.setFont(Font("Courier New", 9.5f, Font::plain));
    m_storageLabel.setColour(Label::textColourId, Colour(kTextColour).withAlpha(0.3f));
    m_storageLabel.setJustificationType(Justification::centredLeft);
    addChildComponent(m_storageLabel);

    // ---- Secondary instance notice ---------------------------------------
    if (!m_processor.isPrimaryInstance())
    {
        m_secondaryNotice.setText(
            "Secondary instance\nTimer managed by primary instance.",
            dontSendNotification);
        m_secondaryNotice.setFont(Font("Courier New", 13.0f, Font::plain));
        m_secondaryNotice.setJustificationType(Justification::centred);
        m_secondaryNotice.setColour(Label::textColourId, Colour(kAccentIdle));
        addAndMakeVisible(m_secondaryNotice);
    }
}

// ============================================================
//  paint
// ============================================================

void PluginEditor::paint(Graphics& g)
{
    g.fillAll(Colour(kBgColour));

    if (m_settingsVisible)
    {
        g.setColour(Colour(kPanelColour));
        g.fillRoundedRectangle(
            Rectangle<float>(10.0f, (float)kMainH + 4.0f,
                (float)kW - 20.0f, (float)kSettingsH - 8.0f), 6.0f);
    }
}

// ============================================================
//  resized
// ============================================================

void PluginEditor::resized()
{
    m_titleLabel.setBounds(14, 10, 180, 22);
    m_statusLabel.setBounds(kW - 220, 10, 172, 22);
    m_gearBtn.setBounds(kW - 42, 8, 28, 26);

    m_activeTimeLabel.setBounds(10, 38, kW - 20, 66);
    m_activeCaption.setBounds(10, 104, kW - 20, 14);
    m_totalTimeLabel.setBounds(10, 120, kW - 20, 30);
    m_totalCaption.setBounds(10, 150, kW - 20, 14);
    m_toastLabel.setBounds(10, 165, kW - 20, 18);

    const int btnY = 188;
    const int btnH = 32;
    const int btnW = 120;
    const int gap = 14;
    const int bx = (kW - (3 * btnW + 2 * gap)) / 2;
    m_startBtn.setBounds(bx, btnY, btnW, btnH);
    m_stopLogBtn.setBounds(bx + btnW + gap, btnY, btnW, btnH);
    m_resetBtn.setBounds(bx + 2 * (btnW + gap), btnY, btnW, btnH);

    m_secondaryNotice.setBounds(getLocalBounds().reduced(20));

    if (m_settingsVisible)
    {
        const int px = 22;
        const int py = kMainH + 12;
        const int rh = 28;
        const int lw = 148;

        m_idleLabel.setBounds(px, py, lw, rh);
        m_idleEditor.setBounds(px + lw + 4, py + 4, 64, 20);
        m_focusToggle.setBounds(px, py + rh, 280, rh);
        m_tagLabel.setBounds(px, py + 2 * rh, lw, rh);
        m_tagCombo.setBounds(px + lw + 4, py + 2 * rh + 4, 150, 20);

        m_exportCSV.setBounds(px, py + 3 * rh + 4, 118, 26);
        m_exportJSON.setBounds(px + 126, py + 3 * rh + 4, 118, 26);
        m_clearBtn.setBounds(px + 256, py + 3 * rh + 4, 130, 26);

        m_storageLabel.setBounds(px, py + 4 * rh + 6, kW - 40, 18);
    }
}

// ============================================================
//  timerCallback (20 Hz)
// ============================================================

void PluginEditor::timerCallback()
{
    if (!m_processor.isPrimaryInstance())
        return;

    // Fix 5: poll OS foreground state
    pollOsFocus();

    auto& detector = m_processor.getActivityDetector();
    auto  status = detector.evaluate();
    auto& engine = m_processor.getTimerEngine();

    // Auto-start on playback
    if (status == ActivityDetector::ActivityStatus::Active)
    {
        if (engine.snapshot().state == TimerEngine::State::Stopped)
        {
            engine.start();
            if (!m_processor.getSessionLogger().hasActiveSession())
                m_processor.getSessionLogger().beginSession();
        }
    }

    engine.tick();

    auto snap = engine.snapshot();
    updateTimerDisplay(snap);
    updateStatusBadge(snap);
    updateButtonStates(snap);
    tickFlash();
    tickNotification();

    if (++m_tickCount % 20 == 0)
    {
        m_processor.getSessionLogger().updateInProgress(snap.totalMs, snap.activeMs);

        if (m_tickCount % 100 == 0)
        {
            PersistenceManager::State ps;
            ps.hasActiveSession = (snap.state != TimerEngine::State::Stopped);
            ps.totalMs = snap.totalMs;
            ps.activeMs = snap.activeMs;
            m_processor.getPersistenceManager().saveHeartbeat(ps);
        }
    }
}

// ============================================================
//  Button actions
// ============================================================

void PluginEditor::onStartPressed()
{
    auto& engine = m_processor.getTimerEngine();
    if (engine.snapshot().state == TimerEngine::State::Running)
        return;

    engine.start();
    if (!m_processor.getSessionLogger().hasActiveSession())
        m_processor.getSessionLogger().beginSession(
            m_tagCombo.getText().toStdString());

    triggerFlash(Colour(kAccentActive));
}

void PluginEditor::onStopOrLogPressed()
{
    auto& engine = m_processor.getTimerEngine();
    auto& logger = m_processor.getSessionLogger();
    auto  snap = engine.snapshot();

    if (snap.state == TimerEngine::State::Stopped)
        return;

    String tag = m_tagCombo.getText();

    if (snap.isActivePhase)
    {
        // "Log Entry": finalise, reset, restart
        logger.endSession(snap.totalMs, snap.activeMs, tag.toStdString());
        engine.stop();
        engine.reset();
        engine.start();
        logger.beginSession();

        triggerFlash(Colour(kAccentActive));
        showNotification(kSymCheck + " Entry logged  " + tag
            + "  " + msToHMSStr(snap.activeMs));
    }
    else
    {
        // "Stop": freeze and log
        engine.stop();
        logger.endSession(snap.totalMs, snap.activeMs, tag.toStdString());
        m_processor.getPersistenceManager().clearHeartbeat();

        triggerFlash(Colour(kAccentIdle));
        showNotification(kSymStop + " Session stopped  " + tag
            + "  " + msToHMSStr(snap.activeMs));
    }
}

void PluginEditor::onResetPressed()
{
    auto& engine = m_processor.getTimerEngine();
    auto  snap = engine.snapshot();

    if (snap.state == TimerEngine::State::Stopped
        && snap.totalMs == 0 && snap.activeMs == 0)
        return;

    // Capture values needed by the async callback
    String   tag = m_tagCombo.getText();
    int64_t  totalMs = snap.totalMs;
    int64_t  activeMs = snap.activeMs;

    // Fix: use showAsync instead of runModalLoop (removed in JUCE 7)
    auto options = MessageBoxOptions()
        .withIconType(MessageBoxIconType::QuestionIcon)
        .withTitle("Reset Session")
        .withMessage("Log the current session and reset the timer to zero?\n\nTag: " + tag)
        .withButton("Log & Reset")
        .withButton("Cancel");

    AlertWindow::showAsync(options, [this, tag, totalMs, activeMs](int result)
        {
            if (result != 1) return;

            auto& eng = m_processor.getTimerEngine();
            auto& log = m_processor.getSessionLogger();

            if (totalMs > 0)
                log.endSession(totalMs, activeMs, tag.toStdString());

            eng.stop();
            eng.reset();
            m_processor.getPersistenceManager().clearHeartbeat();

            showNotification(kSymReset + " Timer reset");
        });
}

// ============================================================
//  Display helpers
// ============================================================

void PluginEditor::updateTimerDisplay(const TimerEngine::Snapshot& snap)
{
    m_activeTimeLabel.setText(msToHMSStr(snap.activeMs), dontSendNotification);
    m_totalTimeLabel.setText(msToHMSStr(snap.totalMs), dontSendNotification);
}

void PluginEditor::updateStatusBadge(const TimerEngine::Snapshot& snap)
{
    String text;
    Colour col;

    if (snap.state == TimerEngine::State::Stopped)
    {
        text = kSymStop + " STOPPED";
        col = Colour(kTextColour).withAlpha(0.35f);
    }
    else if (snap.state == TimerEngine::State::Paused)
    {
        text = kSymPause + " PAUSED";
        col = Colour(kAccentPaused);
    }
    else if (snap.isActivePhase)
    {
        text = kSymActive + " ACTIVE";
        col = Colour(kAccentActive);
    }
    else
    {
        text = kSymIdle + " IDLE";
        col = Colour(kAccentIdle);
    }

    m_statusLabel.setText(text, dontSendNotification);
    m_statusLabel.setColour(Label::textColourId, col);
}

void PluginEditor::updateButtonStates(const TimerEngine::Snapshot& snap)
{
    bool running = (snap.state == TimerEngine::State::Running);
    bool stopped = (snap.state == TimerEngine::State::Stopped);

    // Fix 1: dynamic label
    if (running && snap.isActivePhase)
    {
        m_stopLogBtn.setButtonText("Log Entry");
        m_stopLogBtn.setColour(TextButton::textColourOffId, Colour(kAccentActive));
    }
    else
    {
        m_stopLogBtn.setButtonText("Stop");
        m_stopLogBtn.setColour(TextButton::textColourOffId, Colour(kAccentIdle));
    }

    // Fix 2: enable / disable
    auto setEnabled = [](TextButton& b, bool enabled) {
        b.setEnabled(enabled);
        b.setAlpha(enabled ? 1.0f : 0.35f);
        };

    setEnabled(m_startBtn, !running);
    setEnabled(m_stopLogBtn, !stopped);
    setEnabled(m_resetBtn, snap.totalMs > 0 || snap.activeMs > 0 || running);
}

// ============================================================
//  Flash (Fix 3)
// ============================================================

void PluginEditor::triggerFlash(Colour col)
{
    m_flashColour = col;
    m_flashFrames = kFlashDuration;
}

void PluginEditor::tickFlash()
{
    if (m_flashFrames <= 0)
    {
        m_activeTimeLabel.setColour(Label::textColourId, Colour(kAccentActive));
        return;
    }
    --m_flashFrames;
    float t = static_cast<float>(m_flashFrames) / static_cast<float>(kFlashDuration);
    Colour blended = m_flashColour.interpolatedWith(Colour(kAccentActive), 1.0f - t);
    m_activeTimeLabel.setColour(Label::textColourId, blended);
}

// ============================================================
//  Toast notification
// ============================================================

void PluginEditor::showNotification(const String& msg)
{
    m_toastLabel.setText(msg, dontSendNotification);
    m_toastLabel.setAlpha(1.0f);
    m_toastLabel.setVisible(true);
    m_toastFrames = kNotificationFrames;
}

void PluginEditor::tickNotification()
{
    if (m_toastFrames <= 0) return;
    --m_toastFrames;
    if (m_toastFrames < 20)
        m_toastLabel.setAlpha(static_cast<float>(m_toastFrames) / 20.0f);
    if (m_toastFrames == 0)
        m_toastLabel.setVisible(false);
}

// ============================================================
//  OS focus polling (Fix 5)
// ============================================================

void PluginEditor::pollOsFocus()
{
    bool isForeground = Process::isForegroundProcess();
    if (isForeground == m_wasForeground) return;

    m_wasForeground = isForeground;
    auto& engine = m_processor.getTimerEngine();
    auto& detector = m_processor.getActivityDetector();

    if (isForeground) { engine.signalFocusGained(); detector.onFocusGained(); }
    else { engine.signalFocusLost();   detector.onFocusLost(); }
}

// ============================================================
//  Settings panel toggle
// ============================================================

void PluginEditor::toggleSettings()
{
    m_settingsVisible = !m_settingsVisible;
    setSize(kW, m_settingsVisible ? kMainH + kSettingsH : kMainH);

    for (Component* c : { (Component*)&m_idleLabel,  (Component*)&m_idleEditor,
                          (Component*)&m_focusToggle, (Component*)&m_tagLabel,
                          (Component*)&m_tagCombo,    (Component*)&m_exportCSV,
                          (Component*)&m_exportJSON,  (Component*)&m_clearBtn,
                          (Component*)&m_storageLabel })
        c->setVisible(m_settingsVisible);

    resized();
    repaint();
}

// ============================================================
//  Fix 4: Idle threshold real-time commit
// ============================================================

void PluginEditor::commitIdleThreshold()
{
    auto text = m_idleEditor.getText().trim();
    if (text.isEmpty()) return;
    int val = text.getIntValue();
    if (val < 1) return;

    auto& engine = m_processor.getTimerEngine();
    auto& detector = m_processor.getActivityDetector();
    engine.setIdleThresholdSeconds(val);
    auto cfg = detector.getConfig();
    cfg.idleThresholdSeconds = val;
    detector.setConfig(cfg);
}

// ============================================================
//  Export
// ============================================================

void PluginEditor::handleExport(bool csv)
{
    auto sessions = m_processor.getSessionLogger().allSessions();
    if (sessions.empty())
    {
        AlertWindow::showMessageBoxAsync(
            MessageBoxIconType::InfoIcon,
            "Nothing to export", "No completed sessions recorded yet.");
        return;
    }

    auto chooser = std::make_shared<FileChooser>(
        "Export session log",
        File::getSpecialLocation(File::userDesktopDirectory),
        csv ? "*.csv" : "*.json");

    chooser->launchAsync(
        FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles,
        [sessions, csv, chooser, this](const FileChooser& fc)
        {
            auto result = fc.getResult();
            if (result == File{}) return;

            ExportManager::ExportResult res;
            if (csv)
                res = ExportManager::exportCSV(sessions, result.getFullPathName().toStdString());
            else
                res = ExportManager::exportJSON(sessions, result.getFullPathName().toStdString());

            if (res.success)
                showNotification(kSymCheck + " Exported "
                    + String((int)sessions.size()) + " sessions");
            else
                AlertWindow::showMessageBoxAsync(
                    MessageBoxIconType::WarningIcon, "Export failed", res.errorMessage);
        });
}

// ============================================================
//  Clear all data
// ============================================================

void PluginEditor::handleClearData()
{
    int count = (int)m_processor.getSessionLogger().allSessions().size();

    // Fix: use showAsync instead of runModalLoop (removed in JUCE 7)
    auto options = MessageBoxOptions()
        .withIconType(MessageBoxIconType::WarningIcon)
        .withTitle("Clear All Session Data")
        .withMessage("Permanently delete " + String(count)
            + " session record(s) from disk and memory.\n\nThis cannot be undone.")
        .withButton("Delete All")
        .withButton("Cancel");

    AlertWindow::showAsync(options, [this](int result)
        {
            if (result != 1) return;

            m_processor.getTimerEngine().stop();
            m_processor.getTimerEngine().reset();
            m_processor.getSessionLogger().clearAll();
            m_processor.getPersistenceManager().clearHeartbeat();

            showNotification(kSymCheck + " All session data cleared");
        });
}