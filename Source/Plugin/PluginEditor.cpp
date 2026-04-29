#include "PluginEditor.h"

using namespace juce;

// ============================================================
//  OS-focus listener
// ============================================================

class PluginEditor::FocusListener : public juce::ComponentListener
{
public:
    explicit FocusListener(PluginProcessor& proc) : m_proc(proc) {}

    void componentVisibilityChanged(juce::Component& comp) override
    {
        if (comp.isVisible())
            m_proc.getTimerEngine().signalFocusGained();
        else
            m_proc.getTimerEngine().signalFocusLost();
    }

private:
    PluginProcessor& m_proc;
};

// ============================================================
//  Constructor
// ============================================================

PluginEditor::PluginEditor(PluginProcessor& processor)
    : AudioProcessorEditor(&processor)
    , m_processor(processor)
{
    setSize(600, 360);
    setResizable(false, false);

    // ---- Focus listener ------------------------------------------------
    m_focusListener = std::make_unique<FocusListener>(processor);
    addComponentListener(m_focusListener.get());

    setupControls();

    // ---- Timer engine tick callback ------------------------------------
    processor.getTimerEngine().setTickCallback(
        [this](const TimerEngine::Snapshot& snap) {
            // This is called from timerCallback() already on the message thread
            // so direct UI update is safe.
            juce::MessageManager::callAsync([this, snap] {
                updateTimerDisplay(snap);
                updateStatusBadge(snap);
            });
        });

    // ---- Secondary instance UI ----------------------------------------
    if (!processor.isPrimaryInstance())
    {
        m_secondaryNotice.setText(
            "Secondary instance detected.\nTimer is managed by the primary instance.",
            dontSendNotification);
        m_secondaryNotice.setJustificationType(Justification::centred);
        m_secondaryNotice.setColour(Label::textColourId, Colour(kAccentIdle));
        addAndMakeVisible(m_secondaryNotice);
    }

    startTimerHz(20);
}

PluginEditor::~PluginEditor()
{
    stopTimer();
    removeComponentListener(m_focusListener.get());
}

// ============================================================
//  Setup
// ============================================================

void PluginEditor::setupControls()
{
    auto& engine   = m_processor.getTimerEngine();
    auto& detector = m_processor.getActivityDetector();

    // ---- Title ---------------------------------------------------------
    m_titleLabel.setText("STUDIO TIMER", dontSendNotification);
    m_titleLabel.setFont(Font("Courier New", 13.0f, Font::bold));
    m_titleLabel.setColour(Label::textColourId, Colour(kTextColour).withAlpha(0.5f));
    m_titleLabel.setJustificationType(Justification::left);
    addAndMakeVisible(m_titleLabel);

    // ---- Status badge --------------------------------------------------
    m_statusLabel.setText("● IDLE", dontSendNotification);
    m_statusLabel.setFont(Font("Courier New", 13.0f, Font::bold));
    m_statusLabel.setJustificationType(Justification::right);
    addAndMakeVisible(m_statusLabel);

    // ---- Time displays -------------------------------------------------
    m_activeTimeLabel.setText("00:00:00", dontSendNotification);
    m_activeTimeLabel.setFont(Font("Courier New", 52.0f, Font::plain));
    m_activeTimeLabel.setColour(Label::textColourId, Colour(kAccentActive));
    m_activeTimeLabel.setJustificationType(Justification::centred);
    addAndMakeVisible(m_activeTimeLabel);

    m_activeCaption.setText("ACTIVE", dontSendNotification);
    m_activeCaption.setFont(Font("Courier New", 11.0f, Font::plain));
    m_activeCaption.setColour(Label::textColourId, Colour(kTextColour).withAlpha(0.4f));
    m_activeCaption.setJustificationType(Justification::centred);
    addAndMakeVisible(m_activeCaption);

    m_totalTimeLabel.setText("00:00:00", dontSendNotification);
    m_totalTimeLabel.setFont(Font("Courier New", 22.0f, Font::plain));
    m_totalTimeLabel.setColour(Label::textColourId, Colour(kTextColour).withAlpha(0.55f));
    m_totalTimeLabel.setJustificationType(Justification::centred);
    addAndMakeVisible(m_totalTimeLabel);

    m_totalCaption.setText("TOTAL", dontSendNotification);
    m_totalCaption.setFont(Font("Courier New", 11.0f, Font::plain));
    m_totalCaption.setColour(Label::textColourId, Colour(kTextColour).withAlpha(0.4f));
    m_totalCaption.setJustificationType(Justification::centred);
    addAndMakeVisible(m_totalCaption);

    // ---- Transport buttons ---------------------------------------------
    auto styleBtn = [&](TextButton& btn, Colour textCol) {
        btn.setColour(TextButton::buttonColourId,   Colour(kPanelColour));
        btn.setColour(TextButton::buttonOnColourId,  Colour(kPanelColour).brighter(0.2f));
        btn.setColour(TextButton::textColourOffId,   textCol);
        btn.setColour(TextButton::textColourOnId,    textCol.brighter(0.2f));
        addAndMakeVisible(btn);
    };

    styleBtn(m_startBtn, Colour(kAccentActive));
    styleBtn(m_stopBtn,  Colour(kAccentIdle));
    styleBtn(m_resetBtn, Colour(kTextColour));

    m_startBtn.onClick = [&engine, this] {
        auto snap = engine.snapshot();
        if (snap.state == TimerEngine::State::Stopped ||
            snap.state == TimerEngine::State::Paused)
        {
            engine.start();
            if (!m_processor.getSessionLogger().hasActiveSession())
                m_processor.getSessionLogger().beginSession();
        }
    };

    m_stopBtn.onClick = [&engine, this] {
        if (engine.snapshot().state != TimerEngine::State::Stopped)
        {
            auto snap = engine.snapshot();
            engine.stop();
            m_processor.getSessionLogger().endSession(
                snap.totalMs, snap.activeMs,
                m_tagCombo.getText().toStdString());
            m_processor.getPersistenceManager().clearHeartbeat();
        }
    };

    m_resetBtn.onClick = [&engine, this] {
        engine.stop();
        engine.reset();
        m_processor.getSessionLogger().endSession(0, 0);
        m_processor.getPersistenceManager().clearHeartbeat();
        m_activeTimeLabel.setText("00:00:00", dontSendNotification);
        m_totalTimeLabel.setText("00:00:00",  dontSendNotification);
    };

    // ---- Settings panel ------------------------------------------------
    m_idleLabel.setColour(Label::textColourId, Colour(kTextColour).withAlpha(0.7f));
    addAndMakeVisible(m_idleLabel);

    m_idleEditor.setText(
        String(engine.getIdleThresholdSeconds()), dontSendNotification);
    m_idleEditor.setInputRestrictions(5, "0123456789");
    m_idleEditor.setColour(TextEditor::backgroundColourId, Colour(kBgColour));
    m_idleEditor.setColour(TextEditor::textColourId,       Colour(kTextColour));
    m_idleEditor.setColour(TextEditor::outlineColourId,    Colour(kPanelColour).brighter(0.3f));
    m_idleEditor.onReturnKey = [&engine, this] {
        int val = m_idleEditor.getText().getIntValue();
        if (val > 0) {
            engine.setIdleThresholdSeconds(val);
            auto cfg = m_processor.getActivityDetector().getConfig();
            cfg.idleThresholdSeconds = val;
            m_processor.getActivityDetector().setConfig(cfg);
        }
    };
    addAndMakeVisible(m_idleEditor);

    auto cfg = detector.getConfig();
    m_focusToggle.setToggleState(cfg.focusTrackingEnabled, dontSendNotification);
    m_focusToggle.setColour(ToggleButton::textColourId, Colour(kTextColour).withAlpha(0.7f));
    m_focusToggle.onClick = [&engine, &detector, this] {
        bool enabled = m_focusToggle.getToggleState();
        engine.setFocusTrackingEnabled(enabled);
        auto c = detector.getConfig();
        c.focusTrackingEnabled = enabled;
        detector.setConfig(c);
    };
    addAndMakeVisible(m_focusToggle);

    // ---- Tag combo -----------------------------------------------------
    m_tagLabel.setColour(Label::textColourId, Colour(kTextColour).withAlpha(0.7f));
    addAndMakeVisible(m_tagLabel);

    m_tagCombo.addItem("Mixing",     1);
    m_tagCombo.addItem("Mastering",  2);
    m_tagCombo.addItem("Recording",  3);
    m_tagCombo.addItem("Editing",    4);
    m_tagCombo.addItem("Composing",  5);
    m_tagCombo.addItem("Other",      6);
    m_tagCombo.setSelectedId(1, dontSendNotification);
    m_tagCombo.setColour(ComboBox::backgroundColourId, Colour(kBgColour));
    m_tagCombo.setColour(ComboBox::textColourId,        Colour(kTextColour));
    m_tagCombo.setColour(ComboBox::outlineColourId,     Colour(kPanelColour).brighter(0.3f));
    m_tagCombo.onChange = [this] {
        m_processor.getSessionLogger().setTag(m_tagCombo.getText().toStdString());
    };
    addAndMakeVisible(m_tagCombo);

    // ---- Export buttons ------------------------------------------------
    styleBtn(m_exportCSV,  Colour(kTextColour));
    styleBtn(m_exportJSON, Colour(kTextColour));

    m_exportCSV.onClick  = [this] { handleExport(true);  };
    m_exportJSON.onClick = [this] { handleExport(false); };
}

// ============================================================
//  Layout
// ============================================================

void PluginEditor::paint(Graphics& g)
{
    g.fillAll(Colour(kBgColour));

    // Settings panel background
    auto settingsArea = getLocalBounds()
        .removeFromBottom(150)
        .reduced(12, 0);
    g.setColour(Colour(kPanelColour));
    g.fillRoundedRectangle(settingsArea.toFloat(), 8.0f);

    // Subtle divider
    g.setColour(Colour(0xFF2A2A4E));
    g.drawLine(20, 210, getWidth() - 20, 210, 1.0f);
}

void PluginEditor::resized()
{
    const int w = getWidth();
    const int h = getHeight();

    // Header row
    auto headerRow = Rectangle<int>(16, 12, w - 32, 22);
    m_titleLabel.setBounds(headerRow.removeFromLeft(200));
    m_statusLabel.setBounds(headerRow);

    // Timer display area (top ~half)
    m_activeTimeLabel.setBounds(20, 42, w - 40, 70);
    m_activeCaption.setBounds(20, 112, w - 40, 16);
    m_totalTimeLabel.setBounds(20, 132, w - 40, 36);
    m_totalCaption.setBounds(20, 168, w - 40, 14);

    // Transport buttons
    const int btnY = 192;
    const int btnH = 30;
    const int btnW = 110;
    const int gap  = 12;
    int bx = (w - (3 * btnW + 2 * gap)) / 2;
    m_startBtn.setBounds(bx,           btnY, btnW, btnH);
    m_stopBtn.setBounds(bx + btnW + gap, btnY, btnW, btnH);
    m_resetBtn.setBounds(bx + 2*(btnW + gap), btnY, btnW, btnH);

    // Settings panel
    const int panelY = 228;
    const int panelX = 24;
    const int labelW = 140;
    const int inputW = 70;
    const int rowH   = 26;

    // Row 1: Idle timeout
    m_idleLabel.setBounds(panelX, panelY, labelW, rowH);
    m_idleEditor.setBounds(panelX + labelW + 6, panelY + 3, inputW, 20);

    // Row 2: Focus toggle
    m_focusToggle.setBounds(panelX, panelY + rowH, 280, rowH);

    // Row 3: Tag
    m_tagLabel.setBounds(panelX, panelY + 2 * rowH, labelW, rowH);
    m_tagCombo.setBounds(panelX + labelW + 6, panelY + 2 * rowH + 2, 140, 22);

    // Export buttons
    const int expY = panelY + 3 * rowH + 6;
    m_exportCSV.setBounds(panelX, expY, 130, 26);
    m_exportJSON.setBounds(panelX + 144, expY, 130, 26);

    // Secondary notice (shown when not primary)
    m_secondaryNotice.setBounds(getLocalBounds().reduced(20));
}

// ============================================================
//  Timer tick (20 Hz)
// ============================================================

void PluginEditor::timerCallback()
{
    if (!m_processor.isPrimaryInstance())
        return;

    // 1. Evaluate activity detector
    auto& detector = m_processor.getActivityDetector();
    auto status    = detector.evaluate();

    auto& engine = m_processor.getTimerEngine();

    // Auto-start: if transport begins playing and timer is stopped
    auto cfg = detector.getConfig();
    if (cfg.autoStartOnPlayback && status == ActivityDetector::ActivityStatus::Active)
    {
        if (engine.snapshot().state == TimerEngine::State::Stopped)
        {
            engine.start();
            if (!m_processor.getSessionLogger().hasActiveSession())
                m_processor.getSessionLogger().beginSession();
        }
    }

    // 2. Tick engine (advances accumulators, fires callback)
    engine.tick();

    auto snap = engine.snapshot();

    // 3. Sync logger in-progress totals (~1/sec)
    if (++m_tickCount % 20 == 0)
    {
        m_processor.getSessionLogger().updateInProgress(snap.totalMs, snap.activeMs);

        // 4. Write heartbeat (~every 5 sec)
        if (m_tickCount % 100 == 0)
        {
            PersistenceManager::State ps;
            ps.hasActiveSession = engine.snapshot().state != TimerEngine::State::Stopped;
            ps.totalMs  = snap.totalMs;
            ps.activeMs = snap.activeMs;
            m_processor.getPersistenceManager().saveHeartbeat(ps);
        }
    }
}

// ============================================================
//  Display update
// ============================================================

static String msToHMS(int64_t ms)
{
    if (ms < 0) ms = 0;
    int64_t s = ms / 1000;
    int h = static_cast<int>(s / 3600);
    int m = static_cast<int>((s % 3600) / 60);
    int sc = static_cast<int>(s % 60);
    return String::formatted("%02d:%02d:%02d", h, m, sc);
}

void PluginEditor::updateTimerDisplay(const TimerEngine::Snapshot& snap)
{
    m_activeTimeLabel.setText(msToHMS(snap.activeMs), dontSendNotification);
    m_totalTimeLabel.setText(msToHMS(snap.totalMs),   dontSendNotification);
}

void PluginEditor::updateStatusBadge(const TimerEngine::Snapshot& snap)
{
    String text;
    Colour col;

    if (snap.state == TimerEngine::State::Stopped)
    {
        text = "■ STOPPED";
        col  = Colour(kTextColour).withAlpha(0.4f);
    }
    else if (snap.state == TimerEngine::State::Paused)
    {
        text = "‖ PAUSED";
        col  = Colour(kAccentPaused);
    }
    else if (snap.isActivePhase)
    {
        text = "● ACTIVE";
        col  = Colour(kAccentActive);
    }
    else
    {
        text = "◌ IDLE";
        col  = Colour(kAccentIdle);
    }

    m_statusLabel.setText(text, dontSendNotification);
    m_statusLabel.setColour(Label::textColourId, col);
}

// ============================================================
//  Export
// ============================================================

void PluginEditor::handleExport(bool csv)
{
    auto sessions = m_processor.getSessionLogger().allSessions();

    auto chooser = std::make_shared<FileChooser>(
        "Export session log",
        File::getSpecialLocation(File::userDesktopDirectory),
        csv ? "*.csv" : "*.json");

    chooser->launchAsync(
        FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles,
        [sessions, csv, chooser](const FileChooser& fc) {
            auto result = fc.getResult();
            if (result == File{}) return;

            ExportManager::ExportResult res;
            if (csv)
                res = ExportManager::exportCSV(sessions, result.getFullPathName().toStdString());
            else
                res = ExportManager::exportJSON(sessions, result.getFullPathName().toStdString());

            if (!res.success)
            {
                AlertWindow::showMessageBoxAsync(
                    AlertWindow::WarningIcon, "Export failed", res.errorMessage);
            }
        });
}
