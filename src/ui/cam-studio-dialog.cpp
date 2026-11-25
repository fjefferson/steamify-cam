#include "cam-studio-dialog.hpp"
#include "../ai/cam-ai-client.hpp"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QFormLayout>
#include <QGroupBox>
#include <QFrame>
#include <QMessageBox>
#include <QInputDialog>
#include <QFileDialog>
#include <QSplitter>
#include <QScrollArea>
#include <QCheckBox>
#include <QPointer>
#include <cmath>

namespace SteamifyCam {

namespace {

class CamAiSettingsDialog : public QDialog {
public:
    explicit CamAiSettingsDialog(QWidget *parent = nullptr) : QDialog(parent) {
        setWindowTitle(tr("Configurar Provedor de IA — Steamify Cam"));
        setMinimumWidth(460);
        setStyleSheet(
            "QDialog { background-color: #17191e; color: #dcdfe4; }"
            "QLabel { color: #dcdfe4; font-size: 12px; }"
            "QLineEdit, QComboBox { background-color: #21252b; color: #ffffff; border: 1px solid #333a4c; border-radius: 5px; padding: 6px; }"
            "QLineEdit:focus, QComboBox:focus { border-color: #9146FF; }"
            "QPushButton { background-color: #2c313a; color: #ffffff; border: 1px solid #3e4452; border-radius: 5px; padding: 6px 14px; font-weight: bold; }"
            "QPushButton:hover { background-color: #3e4452; }"
        );

        auto *layout = new QVBoxLayout(this);
        layout->setSpacing(12);
        layout->setContentsMargins(16, 16, 16, 16);

        auto *title = new QLabel(tr("<b>Escolha a IA para gerar filtros por texto (Vibe Prompt)</b>"), this);
        title->setStyleSheet("font-size: 13px; color: #ffffff;");
        layout->addWidget(title);

        auto *form = new QFormLayout();
        form->setSpacing(8);

        providerCombo = new QComboBox(this);
        providerCombo->addItem("Google Gemini (Grátis / Rápido)", "gemini");
        providerCombo->addItem("Groq (Llama 3.3 70B — Grátis / Ultra-rápido)", "groq");
        providerCombo->addItem("OpenAI (ChatGPT)", "openai");
        providerCombo->addItem("Ollama Local (100% Offline no seu PC)", "ollama");
        form->addRow(tr("Provedor:"), providerCombo);

        keyOrUrlEdit = new QLineEdit(this);
        keyOrUrlEdit->setEchoMode(QLineEdit::Password);
        keyOrUrlLabel = new QLabel(tr("Chave API:"), this);
        form->addRow(keyOrUrlLabel, keyOrUrlEdit);

        modelCombo = new QComboBox(this);
        modelCombo->setEditable(true);
        form->addRow(tr("Modelo:"), modelCombo);

        auto *showCheck = new QCheckBox(tr("Mostrar chave"), this);
        showCheck->setStyleSheet("color: #abb2bf; font-size: 11px;");
        connect(showCheck, &QCheckBox::toggled, this, [this](bool on) {
            keyOrUrlEdit->setEchoMode(on ? QLineEdit::Normal : QLineEdit::Password);
        });
        form->addRow("", showCheck);

        layout->addLayout(form);

        hintLabel = new QLabel(this);
        hintLabel->setWordWrap(true);
        hintLabel->setStyleSheet("color: #7f8c8d; font-size: 11px;");
        layout->addWidget(hintLabel);

        testStatusLabel = new QLabel(this);
        testStatusLabel->setWordWrap(true);
        testStatusLabel->setVisible(false);
        testStatusLabel->setStyleSheet("font-size: 11px; padding: 4px 6px; border-radius: 4px;");
        layout->addWidget(testStatusLabel);

        auto *btnRow = new QHBoxLayout();
        testBtn = new QPushButton(tr("Testar Conexão"), this);
        testBtn->setCursor(Qt::PointingHandCursor);
        testBtn->setStyleSheet(
            "QPushButton { background-color: #163b2f; color: #34d399; border: 1px solid #10b981; border-radius: 5px; padding: 7px 14px; font-weight: bold; }"
            "QPushButton:hover { background-color: #10b981; color: #ffffff; }"
            "QPushButton:disabled { background-color: #1e222b; color: #636d83; border-color: #2d3340; }"
        );
        btnRow->addWidget(testBtn);

        if (CamAiClient::instance().hasSteamifyLiveConfig()) {
            auto *importLiveBtn = new QPushButton(tr("Puxar do Steamify Live"), this);
            importLiveBtn->setCursor(Qt::PointingHandCursor);
            importLiveBtn->setStyleSheet(
                "QPushButton { background-color: #2e263d; color: #dfd3f7; border: 1px solid #9146FF; border-radius: 5px; padding: 7px 12px; font-weight: bold; font-size: 11px; }"
                "QPushButton:hover { background-color: #3b2d54; color: #ffffff; }"
            );
            connect(importLiveBtn, &QPushButton::clicked, this, [this]() {
                if (CamAiClient::instance().importFromSteamifyLive(true)) {
                    int idx = providerCombo->findData(CamAiClient::instance().getProvider());
                    if (idx >= 0) providerCombo->setCurrentIndex(idx);
                    refreshFieldsFromProvider();
                    testStatusLabel->setVisible(true);
                    testStatusLabel->setText(tr("Configuração de IA importada do Steamify Live!"));
                    testStatusLabel->setStyleSheet("color: #34d399; background-color: #132a1d; border: 1px solid #10b981; border-radius: 4px; padding: 6px; font-size: 11px; font-weight: bold;");
                } else {
                    testStatusLabel->setVisible(true);
                    testStatusLabel->setText(tr("Nenhuma chave válida encontrada no Steamify Live."));
                    testStatusLabel->setStyleSheet("color: #fbbf24; background-color: #2e2614; border: 1px solid #d97706; border-radius: 4px; padding: 6px; font-size: 11px;");
                }
            });
            btnRow->addWidget(importLiveBtn);
        }

        btnRow->addStretch(1);
        auto *cancelBtn = new QPushButton(tr("Cancelar"), this);
        auto *saveBtn = new QPushButton(tr("Salvar Configuração"), this);
        saveBtn->setStyleSheet(
            "QPushButton { background-color: #9146FF; color: #ffffff; border: none; border-radius: 5px; padding: 7px 16px; font-weight: bold; }"
            "QPushButton:hover { background-color: #772ce8; }"
        );
        btnRow->addWidget(cancelBtn);
        btnRow->addWidget(saveBtn);
        layout->addLayout(btnRow);

        auto &ai = CamAiClient::instance();
        int idx = providerCombo->findData(ai.getProvider());
        if (idx >= 0) providerCombo->setCurrentIndex(idx);
        refreshFieldsFromProvider();

        connect(providerCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this]() {
            refreshFieldsFromProvider();
            if (testStatusLabel) testStatusLabel->setVisible(false);
        });
        connect(testBtn, &QPushButton::clicked, this, [this]() {
            QString prov = providerCombo->currentData().toString();
            testBtn->setEnabled(false);
            testBtn->setText(tr("Testando..."));
            testStatusLabel->setVisible(true);
            testStatusLabel->setText(tr("Testando conexão com a IA..."));
            testStatusLabel->setStyleSheet("color: #fbbf24; background-color: #2e2614; border: 1px solid #d97706; border-radius: 4px; padding: 6px; font-size: 11px;");

            QPointer<CamAiSettingsDialog> self(this);
            CamAiClient::instance().testConnection(prov, keyOrUrlEdit->text(), modelCombo->currentText(),
                [self](bool ok, const QString &msg) {
                    if (!self) return;
                    self->testBtn->setEnabled(true);
                    self->testBtn->setText(tr("Testar Conexão"));
                    self->testStatusLabel->setVisible(true);
                    self->testStatusLabel->setText(msg);
                    if (ok) {
                        self->testStatusLabel->setStyleSheet("color: #34d399; background-color: #132a1d; border: 1px solid #10b981; border-radius: 4px; padding: 6px; font-size: 11px; font-weight: bold;");
                    } else {
                        self->testStatusLabel->setStyleSheet("color: #fca5a5; background-color: #3b1818; border: 1px solid #b91c1c; border-radius: 4px; padding: 6px; font-size: 11px;");
                    }
                });
        });
        connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);
        connect(saveBtn, &QPushButton::clicked, this, [this]() {
            auto &aiClient = CamAiClient::instance();
            QString prov = providerCombo->currentData().toString();
            aiClient.setProvider(prov);
            if (prov == "gemini") {
                aiClient.setGeminiKey(keyOrUrlEdit->text());
                aiClient.setGeminiModel(modelCombo->currentText());
            } else if (prov == "groq") {
                aiClient.setGroqKey(keyOrUrlEdit->text());
                aiClient.setGroqModel(modelCombo->currentText());
            } else if (prov == "openai") {
                aiClient.setOpenAiKey(keyOrUrlEdit->text());
                aiClient.setOpenAiModel(modelCombo->currentText());
            } else {
                aiClient.setOllamaUrl(keyOrUrlEdit->text());
                aiClient.setOllamaModel(modelCombo->currentText());
            }
            accept();
        });
    }

private:
    void refreshFieldsFromProvider() {
        auto &ai = CamAiClient::instance();
        QString prov = providerCombo->currentData().toString();
        modelCombo->clear();

        if (prov == "ollama") {
            keyOrUrlLabel->setText(tr("URL Ollama:"));
            keyOrUrlEdit->setEchoMode(QLineEdit::Normal);
            keyOrUrlEdit->setText(ai.getOllamaUrl().isEmpty() ? "http://localhost:11434" : ai.getOllamaUrl());
            modelCombo->addItems({"llama3.2", "qwen2.5"});
            modelCombo->setCurrentText(ai.getOllamaModel().isEmpty() ? "llama3.2" : ai.getOllamaModel());
            hintLabel->setText(tr("Roda 100% offline se você tiver o Ollama rodando localmente."));
        } else if (prov == "groq") {
            keyOrUrlLabel->setText(tr("Groq API Key:"));
            keyOrUrlEdit->setEchoMode(QLineEdit::Password);
            keyOrUrlEdit->setText(ai.getGroqKey());
            modelCombo->addItems({"llama-3.3-70b-versatile", "llama-3.1-8b-instant"});
            modelCombo->setCurrentText(ai.getGroqModel().isEmpty() ? "llama-3.3-70b-versatile" : ai.getGroqModel());
            hintLabel->setText(tr("Chave gratuita disponível em console.groq.com (resposta instantânea)."));
        } else if (prov == "openai") {
            keyOrUrlLabel->setText(tr("OpenAI API Key:"));
            keyOrUrlEdit->setEchoMode(QLineEdit::Password);
            keyOrUrlEdit->setText(ai.getOpenAiKey());
            modelCombo->addItems({"gpt-4o-mini", "gpt-4.1-mini"});
            modelCombo->setCurrentText(ai.getOpenAiModel().isEmpty() ? "gpt-4o-mini" : ai.getOpenAiModel());
            hintLabel->setText(tr("Chave gerada em platform.openai.com."));
        } else {
            keyOrUrlLabel->setText(tr("Gemini API Key:"));
            keyOrUrlEdit->setEchoMode(QLineEdit::Password);
            keyOrUrlEdit->setText(ai.getGeminiKey());
            modelCombo->addItems({"gemini-3.5-flash-lite", "gemini-3.8-flash", "gemini-3.6-flash"});
            QString curGem = ai.getGeminiModel();
            if (curGem.isEmpty() || curGem == "gemini-2.5-flash") curGem = "gemini-3.5-flash-lite";
            modelCombo->setCurrentText(curGem);
            hintLabel->setText(tr("Chave gratuita disponível em aistudio.google.com (3.5-flash-lite, 3.8-flash, 3.6-flash)."));
        }
    }

    QComboBox *providerCombo = nullptr;
    QLabel *keyOrUrlLabel = nullptr;
    QLineEdit *keyOrUrlEdit = nullptr;
    QComboBox *modelCombo = nullptr;
    QLabel *hintLabel = nullptr;
    QLabel *testStatusLabel = nullptr;
    QPushButton *testBtn = nullptr;
};

} // namespace

CamStudioDialog::CamStudioDialog(obs_source_t *initialTarget, QWidget *parent)
    : QDialog(parent), preferredTarget(initialTarget) {
    setupUi();
    refreshTargetFilters();
    reloadPresetsList();

    connect(&CamAiClient::instance(), &CamAiClient::filterGenerated, this,
        [this](const CamStyleParams &preset, int pTok, int cTok) {
            generateAiBtn->setEnabled(true);
            generateAiBtn->setText(tr("Gerar && Aplicar com IA"));

            CamPresetManager::instance().addOrUpdateCustomPreset(preset);
            reloadPresetsList(preset.id);
            loadParamsIntoSliders(preset);
            currentParams = preset;

            obs_source_t *target = currentTargetFilter();
            if (target) {
                applyStyleToCamFilter(target, preset);
                aiStatusLabel->setText(tr("Filtro '%1' gerado e aplicado na webcam (%2 tokens)!").arg(preset.name).arg(pTok + cTok));
            } else {
                aiStatusLabel->setText(tr("Filtro '%1' gerado e salvo! Adicione o filtro na webcam para aplicar.").arg(preset.name));
            }
            aiStatusLabel->setStyleSheet("color: #34d399; font-size: 11px; font-weight: bold;");
        });

    connect(&CamAiClient::instance(), &CamAiClient::errorOccurred, this,
        [this](const QString &err) {
            generateAiBtn->setEnabled(true);
            generateAiBtn->setText(tr("Gerar && Aplicar com IA"));
            aiStatusLabel->setText(err);
            aiStatusLabel->setStyleSheet("color: #f87171; font-size: 11px;");
        });

    perfTimer = new QTimer(this);
    connect(perfTimer, &QTimer::timeout, this, &CamStudioDialog::updatePerfBadge);
    perfTimer->start(800);
    updatePerfBadge();
}

void CamStudioDialog::selectTargetFilter(obs_source_t *target) {
    preferredTarget = target;
    refreshTargetFilters();
}

void CamStudioDialog::setupUi() {
    setWindowTitle(tr("Steamify Cam — Estúdio de Filtros & IA"));
    resize(840, 600);
    setStyleSheet(
        "QDialog { background-color: #17191e; color: #dcdfe4; }"
        "QLabel { color: #dcdfe4; }"
        "QGroupBox { background-color: #1e222b; border: 1px solid #2d3340; border-radius: 8px; margin-top: 12px; padding-top: 16px; font-weight: bold; color: #e5e9f0; }"
        "QGroupBox::title { subcontrol-origin: margin; left: 10px; padding: 0 6px; }"
        "QLineEdit, QComboBox { background-color: #161920; color: #ffffff; border: 1px solid #333a4c; border-radius: 5px; padding: 6px; }"
        "QLineEdit:focus, QComboBox:focus { border-color: #9146FF; }"
        "QListWidget { background-color: #161920; border: 1px solid #2d3340; border-radius: 6px; color: #dcdfe4; outline: none; }"
        "QListWidget::item { padding: 7px 10px; border-bottom: 1px solid #20242e; }"
        "QListWidget::item:selected { background-color: #3b2d54; color: #ffffff; border-left: 3px solid #9146FF; }"
        "QListWidget::item:hover { background-color: #252a36; }"
        "QSlider::groove:horizontal { height: 5px; background: #2d3340; border-radius: 2px; }"
        "QSlider::handle:horizontal { width: 14px; height: 14px; margin: -5px 0; border-radius: 7px; background: #9146FF; }"
        "QSlider::sub-page:horizontal { background: #9146FF; border-radius: 2px; }"
    );

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(12, 12, 12, 12);
    root->setSpacing(10);

    // 1. Barra Superior: Filtro Alvo + Medidor de Performance na GPU
    auto *topCard = new QFrame(this);
    topCard->setStyleSheet("QFrame { background-color: #1e222b; border: 1px solid #2d3340; border-radius: 8px; }");
    auto *topRow = new QHBoxLayout(topCard);
    topRow->setContentsMargins(12, 8, 12, 8);
    topRow->setSpacing(10);

    auto *targetLbl = new QLabel(tr("Filtro Alvo:"), topCard);
    targetLbl->setStyleSheet("font-weight: bold; border: none;");
    topRow->addWidget(targetLbl);

    targetCombo = new QComboBox(topCard);
    targetCombo->setMinimumWidth(220);
    topRow->addWidget(targetCombo, 1);

    auto *addFilterBtn = new QPushButton(tr("+ Adicionar na Fonte"), topCard);
    addFilterBtn->setCursor(Qt::PointingHandCursor);
    addFilterBtn->setToolTip(tr("Adiciona automaticamente o filtro 'Steamify Cam — Visual & Cor' à sua Webcam ou fonte de vídeo"));
    addFilterBtn->setStyleSheet(
        "QPushButton { background-color: #163b2f; color: #34d399; border: 1px solid #10b981; border-radius: 5px; padding: 5px 10px; font-size: 11px; font-weight: bold; }"
        "QPushButton:hover { background-color: #10b981; color: #ffffff; }"
    );
    connect(addFilterBtn, &QPushButton::clicked, this, &CamStudioDialog::onAddFilterToSourceClicked);
    topRow->addWidget(addFilterBtn);

    auto *refreshTargetsBtn = new QPushButton(tr("Atualizar"), topCard);
    refreshTargetsBtn->setCursor(Qt::PointingHandCursor);
    refreshTargetsBtn->setStyleSheet(
        "QPushButton { background-color: #2c313a; color: #dcdfe4; border: 1px solid #3e4452; border-radius: 5px; padding: 5px 10px; font-size: 11px; }"
        "QPushButton:hover { background-color: #3e4452; color: #ffffff; }"
    );
    connect(refreshTargetsBtn, &QPushButton::clicked, this, &CamStudioDialog::refreshTargetFilters);
    topRow->addWidget(refreshTargetsBtn);

    perfBadgeLabel = new QLabel(tr("GPU: -- ms"), topCard);
    perfBadgeLabel->setStyleSheet(
        "background-color: #132a1d; color: #53fc18; border: 1px solid #234d1b; border-radius: 6px; padding: 5px 10px; font-size: 11px; font-weight: bold;"
    );
    topRow->addWidget(perfBadgeLabel);

    root->addWidget(topCard);

    // 2. Card de Criador com IA ("Vibe Prompt")
    auto *aiGroup = new QGroupBox(tr("Criador de Filtro com IA (Vibe Prompt)"), this);
    auto *aiLayout = new QVBoxLayout(aiGroup);
    aiLayout->setSpacing(8);

    auto *promptRow = new QHBoxLayout();
    promptEdit = new QLineEdit(aiGroup);
    promptEdit->setPlaceholderText(tr("Ex: clima de filme de terror anos 80 azulado com contraste forte e leve grão..."));
    connect(promptEdit, &QLineEdit::returnPressed, this, &CamStudioDialog::onGenerateAiClicked);

    generateAiBtn = new QPushButton(tr("Gerar && Aplicar com IA"), aiGroup);
    generateAiBtn->setCursor(Qt::PointingHandCursor);
    generateAiBtn->setStyleSheet(
        "QPushButton { background-color: #9146FF; color: #ffffff; border: none; border-radius: 5px; padding: 7px 14px; font-weight: bold; }"
        "QPushButton:hover { background-color: #772ce8; }"
        "QPushButton:disabled { background-color: #3b2d54; color: #888; }"
    );
    connect(generateAiBtn, &QPushButton::clicked, this, &CamStudioDialog::onGenerateAiClicked);

    configAiBtn = new QPushButton(tr("Configurar IA"), aiGroup);
    configAiBtn->setCursor(Qt::PointingHandCursor);
    configAiBtn->setStyleSheet(
        "QPushButton { background-color: #21252b; color: #dfd3f7; border: 1px solid #3d4251; border-radius: 5px; padding: 7px 12px; font-weight: bold; }"
        "QPushButton:hover { border-color: #9146FF; color: #ffffff; }"
    );
    connect(configAiBtn, &QPushButton::clicked, this, &CamStudioDialog::onConfigureAiClicked);

    promptRow->addWidget(promptEdit, 1);
    promptRow->addWidget(generateAiBtn);
    promptRow->addWidget(configAiBtn);
    aiLayout->addLayout(promptRow);

    // Sugestões rápidas clicáveis
    auto *chipsRow = new QHBoxLayout();
    chipsRow->setSpacing(6);
    QStringList quickVibes = {
        tr("Estúdio limpo e iluminado"),
        tr("Terror frio anos 80 azulado"),
        tr("Pôr do sol dourado quente"),
        tr("Cyberpunk neon roxo"),
        tr("Filme noir P&B dramático")
    };
    for (const QString &vibe : quickVibes) {
        auto *chip = new QPushButton(vibe, aiGroup);
        chip->setCursor(Qt::PointingHandCursor);
        chip->setStyleSheet(
            "QPushButton { background-color: #161920; color: #abb2bf; border: 1px solid #2d3340; border-radius: 10px; padding: 3px 9px; font-size: 10px; }"
            "QPushButton:hover { border-color: #9146FF; color: #ffffff; }"
        );
        connect(chip, &QPushButton::clicked, this, [this, vibe]() {
            promptEdit->setText(vibe);
            promptEdit->setFocus();
        });
        chipsRow->addWidget(chip);
    }
    chipsRow->addStretch(1);

    aiProviderBadge = new QLabel(CamAiClient::instance().currentProviderDisplay(), aiGroup);
    aiProviderBadge->setStyleSheet("color: #7f8c8d; font-size: 10px;");
    chipsRow->addWidget(aiProviderBadge);
    aiLayout->addLayout(chipsRow);

    aiStatusLabel = new QLabel(aiGroup);
    aiStatusLabel->setWordWrap(true);
    aiStatusLabel->setStyleSheet("color: #7f8c8d; font-size: 11px;");
    aiLayout->addWidget(aiStatusLabel);

    root->addWidget(aiGroup);

    // 3. Corpo Principal: Lista de Presets (Esquerda) + Ajuste Fino (Direita)
    auto *splitter = new QSplitter(Qt::Horizontal, this);

    // Esquerda: Presets
    auto *leftPanel = new QGroupBox(tr("Presets (Nativos && IA)"), splitter);
    auto *leftLayout = new QVBoxLayout(leftPanel);
    leftLayout->setSpacing(8);

    presetsList = new QListWidget(leftPanel);
    connect(presetsList, &QListWidget::currentRowChanged, this, &CamStudioDialog::onPresetItemSelected);
    leftLayout->addWidget(presetsList, 1);

    auto *presetBtns1 = new QHBoxLayout();
    savePresetBtn = new QPushButton(tr("Salvar Atual"), leftPanel);
    deleteBtn = new QPushButton(tr("Excluir"), leftPanel);
    savePresetBtn->setStyleSheet("QPushButton { background-color: #21252b; color: #34d399; border: 1px solid #10b981; border-radius: 5px; padding: 5px 8px; font-size: 11px; font-weight: bold; } QPushButton:hover { background-color: #10b981; color: #ffffff; }");
    deleteBtn->setStyleSheet("QPushButton { background-color: #21252b; color: #f87171; border: 1px solid #3d4251; border-radius: 5px; padding: 5px 8px; font-size: 11px; } QPushButton:hover { background-color: #7f1d1d; color: #ffffff; }");
    connect(savePresetBtn, &QPushButton::clicked, this, &CamStudioDialog::onSavePresetClicked);
    connect(deleteBtn, &QPushButton::clicked, this, &CamStudioDialog::onDeletePresetClicked);
    presetBtns1->addWidget(savePresetBtn, 1);
    presetBtns1->addWidget(deleteBtn);
    leftLayout->addLayout(presetBtns1);

    auto *presetBtns2 = new QHBoxLayout();
    importBtn = new QPushButton(tr("Importar JSON"), leftPanel);
    exportBtn = new QPushButton(tr("Exportar JSON"), leftPanel);
    importBtn->setStyleSheet("QPushButton { background-color: #21252b; color: #abb2bf; border: 1px solid #333a4c; border-radius: 5px; padding: 5px 8px; font-size: 11px; } QPushButton:hover { color: #ffffff; border-color: #5c6370; }");
    exportBtn->setStyleSheet("QPushButton { background-color: #21252b; color: #abb2bf; border: 1px solid #333a4c; border-radius: 5px; padding: 5px 8px; font-size: 11px; } QPushButton:hover { color: #ffffff; border-color: #5c6370; }");
    connect(importBtn, &QPushButton::clicked, this, &CamStudioDialog::onImportPresetClicked);
    connect(exportBtn, &QPushButton::clicked, this, &CamStudioDialog::onExportPresetClicked);
    presetBtns2->addWidget(importBtn, 1);
    presetBtns2->addWidget(exportBtn, 1);
    leftLayout->addLayout(presetBtns2);

    // Direita: Parâmetros & Ajuste ao Vivo
    auto *rightPanel = new QGroupBox(tr("Ajuste Fino ao Vivo"), splitter);
    auto *rightLayout = new QVBoxLayout(rightPanel);
    rightLayout->setSpacing(8);

    presetTitleLabel = new QLabel(tr("Selecione ou gere um preset"), rightPanel);
    presetTitleLabel->setStyleSheet("font-size: 13px; font-weight: bold; color: #ffffff;");
    rightLayout->addWidget(presetTitleLabel);

    presetDescLabel = new QLabel(rightPanel);
    presetDescLabel->setWordWrap(true);
    presetDescLabel->setStyleSheet("font-size: 11px; color: #abb2bf;");
    rightLayout->addWidget(presetDescLabel);

    auto *scroll = new QScrollArea(rightPanel);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setStyleSheet("background: transparent;");

    auto *slidersWidget = new QWidget(scroll);
    auto *grid = new QGridLayout(slidersWidget);
    grid->setContentsMargins(0, 4, 8, 4);
    grid->setSpacing(6);

    int rowIdx = 0;
    auto addSlider = [&](const QString &label, QSlider *&sliderOut, QLabel *&valOut) {
        auto *lbl = new QLabel(label, slidersWidget);
        lbl->setStyleSheet("font-size: 11px; color: #dcdfe4;");
        sliderOut = new QSlider(Qt::Horizontal, slidersWidget);
        sliderOut->setRange(0, 200);
        valOut = new QLabel("0.00", slidersWidget);
        valOut->setFixedWidth(44);
        valOut->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        valOut->setStyleSheet("font-size: 11px; color: #abb2bf; font-family: monospace;");

        connect(sliderOut, &QSlider::valueChanged, this, &CamStudioDialog::onSliderChanged);

        grid->addWidget(lbl, rowIdx, 0);
        grid->addWidget(sliderOut, rowIdx, 1);
        grid->addWidget(valOut, rowIdx, 2);
        rowIdx++;
    };

    addSlider(tr("Suavização de Pele:"), skinSlider, skinVal);
    addSlider(tr("Glow / Luz Suave:"), glowSlider, glowVal);
    addSlider(tr("Brilho:"), brightSlider, brightVal);
    addSlider(tr("Contraste:"), contrastSlider, contrastVal);
    addSlider(tr("Saturação:"), satSlider, satVal);
    addSlider(tr("Temperatura:"), tempSlider, tempVal);
    addSlider(tr("Matiz (Tint):"), tintSlider, tintVal);
    addSlider(tr("Vinheta:"), vigSlider, vigVal);
    addSlider(tr("Grão de Filme:"), grainSlider, grainVal);
    addSlider(tr("Split-Toning:"), splitSlider, splitVal);

    scroll->setWidget(slidersWidget);
    rightLayout->addWidget(scroll, 1);

    auto *applyRow = new QHBoxLayout();
    applyBtn = new QPushButton(tr("Aplicar no Filtro Selecionado"), rightPanel);
    applyBtn->setCursor(Qt::PointingHandCursor);
    applyBtn->setStyleSheet(
        "QPushButton { background-color: #163b2f; color: #34d399; border: 1px solid #10b981; border-radius: 5px; padding: 8px 14px; font-weight: bold; }"
        "QPushButton:hover { background-color: #10b981; color: #ffffff; }"
    );
    connect(applyBtn, &QPushButton::clicked, this, &CamStudioDialog::onApplyToFilterClicked);

    auto *closeBtn = new QPushButton(tr("Fechar"), rightPanel);
    closeBtn->setStyleSheet("QPushButton { background-color: #2c313a; color: #ffffff; border: 1px solid #3e4452; border-radius: 5px; padding: 8px 16px; } QPushButton:hover { background-color: #3e4452; }");
    connect(closeBtn, &QPushButton::clicked, this, &QDialog::accept);

    applyRow->addWidget(applyBtn, 1);
    applyRow->addWidget(closeBtn);
    rightLayout->addLayout(applyRow);

    splitter->addWidget(leftPanel);
    splitter->addWidget(rightPanel);
    splitter->setStretchFactor(0, 2);
    splitter->setStretchFactor(1, 3);
    root->addWidget(splitter, 1);

    connect(targetCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &CamStudioDialog::onTargetFilterChanged);
}

void CamStudioDialog::refreshTargetFilters() {
    if (!targetCombo) return;
    targetCombo->blockSignals(true);
    targetCombo->clear();

    const QList<CamFilterInstanceInfo> filters = getActiveCamFilters();
    int selectIdx = 0;

    if (filters.isEmpty()) {
        targetCombo->addItem(tr("Nenhum filtro 'Steamify Cam' ativo (adicione na Webcam)"), QVariant::fromValue<quintptr>(0));
    } else {
        for (int i = 0; i < filters.size(); ++i) {
            const auto &f = filters[i];
            QString label = QString("%1 -> %2").arg(f.parentName, f.filterName);
            targetCombo->addItem(label, QVariant::fromValue<quintptr>(reinterpret_cast<quintptr>(f.filterSource)));
            if (preferredTarget && f.filterSource == preferredTarget) {
                selectIdx = i;
            }
        }
        targetCombo->setCurrentIndex(selectIdx);
    }

    targetCombo->blockSignals(false);
    onTargetFilterChanged(targetCombo->currentIndex());
}

void CamStudioDialog::onAddFilterToSourceClicked() {
    QStringList sources = getVideoSourceNames();
    if (sources.isEmpty()) {
        QMessageBox::information(this, tr("Nenhuma fonte de vídeo"),
            tr("Nenhuma Webcam ou fonte de vídeo foi encontrada no OBS ainda. Adicione sua Webcam primeiro em Fontes."));
        return;
    }

    bool ok = false;
    QString chosen = QInputDialog::getItem(
        this,
        tr("Adicionar Filtro Steamify Cam"),
        tr("Escolha a Webcam / Fonte para aplicar o filtro:"),
        sources,
        0,
        false,
        &ok
    );
    if (!ok || chosen.isEmpty()) return;

    obs_source_t *newFlt = addCamFilterToSource(chosen, tr("Steamify Cam — Visual & Cor"));
    if (newFlt) {
        preferredTarget = newFlt;
        refreshTargetFilters();
        // Aplica o preset atualmente selecionado nos sliders se houver
        applyStyleToCamFilter(newFlt, collectParamsFromSliders());
    }
}

obs_source_t *CamStudioDialog::currentTargetFilter() const {
    if (!targetCombo) return nullptr;
    quintptr ptr = targetCombo->currentData().value<quintptr>();
    return reinterpret_cast<obs_source_t *>(ptr);
}

void CamStudioDialog::updatePerfBadge() {
    if (!perfBadgeLabel) return;
    obs_source_t *target = currentTargetFilter();
    if (!target) {
        perfBadgeLabel->setText(tr("GPU: -- ms"));
        perfBadgeLabel->setStyleSheet("background-color: #21252b; color: #7f8c8d; border: 1px solid #333a4c; border-radius: 6px; padding: 5px 10px; font-size: 11px; font-weight: bold;");
        return;
    }

    for (const auto &f : getActiveCamFilters()) {
        if (f.filterSource == target) {
            QString text = QString("GPU: %1 ms  |  CPU: %2 ms")
                               .arg(QString::number(f.gpuMs, 'f', 2), QString::number(f.cpuMs, 'f', 2));
            perfBadgeLabel->setText(text);
            if (f.gpuMs < 2.0) {
                perfBadgeLabel->setStyleSheet("background-color: #132a1d; color: #53fc18; border: 1px solid #234d1b; border-radius: 6px; padding: 5px 10px; font-size: 11px; font-weight: bold;");
            } else if (f.gpuMs < 6.0) {
                perfBadgeLabel->setStyleSheet("background-color: #2e2614; color: #fbbf24; border: 1px solid #d97706; border-radius: 6px; padding: 5px 10px; font-size: 11px; font-weight: bold;");
            } else {
                perfBadgeLabel->setStyleSheet("background-color: #3b1818; color: #fca5a5; border: 1px solid #b91c1c; border-radius: 6px; padding: 5px 10px; font-size: 11px; font-weight: bold;");
            }
            return;
        }
    }
}

void CamStudioDialog::onTargetFilterChanged(int) {
    obs_source_t *target = currentTargetFilter();
    if (target) {
        CamStyleParams active = readStyleFromCamFilter(target);
        currentParams = active;
        loadParamsIntoSliders(active);
    }
    updatePerfBadge();
}

void CamStudioDialog::reloadPresetsList(const QString &selectId) {
    if (!presetsList) return;
    presetsList->blockSignals(true);
    presetsList->clear();

    const QList<CamStyleParams> all = CamPresetManager::instance().getAllPresets();
    int selectRow = -1;
    for (int i = 0; i < all.size(); ++i) {
        const auto &p = all[i];
        QString label = p.isAiGenerated ? QString("[IA] %1").arg(p.name) : p.name;
        auto *item = new QListWidgetItem(label, presetsList);
        item->setData(Qt::UserRole, p.id);
        if (!p.description.isEmpty()) item->setToolTip(p.description);
        if (!selectId.isEmpty() && p.id == selectId) {
            selectRow = i;
        }
    }

    if (selectRow >= 0) {
        presetsList->setCurrentRow(selectRow);
    }
    presetsList->blockSignals(false);
    if (selectRow >= 0) {
        onPresetItemSelected(selectRow);
    }
}

void CamStudioDialog::onPresetItemSelected(int row) {
    if (!presetsList || row < 0 || row >= presetsList->count()) return;
    QString id = presetsList->item(row)->data(Qt::UserRole).toString();
    const CamStyleParams *p = CamPresetManager::instance().findById(id);
    if (!p) return;

    currentParams = *p;
    presetTitleLabel->setText(p->name);
    QString desc = p->description;
    if (!p->promptUsed.isEmpty()) {
        desc += QString("  (Prompt: \"%1\")").arg(p->promptUsed);
    }
    presetDescLabel->setText(desc);
    deleteBtn->setEnabled(!p->isBuiltIn);
    loadParamsIntoSliders(*p);

    obs_source_t *target = currentTargetFilter();
    if (target) {
        applyStyleToCamFilter(target, *p);
    }
}

void CamStudioDialog::setSliderRowValue(QSlider *slider, QLabel *valLabel, double val, double minVal, double maxVal) {
    if (!slider || !valLabel) return;
    double norm = (val - minVal) / (maxVal - minVal);
    int pos = static_cast<int>(std::round(std::max(0.0, std::min(1.0, norm)) * 200.0));
    slider->setValue(pos);
    valLabel->setText(QString::number(val, 'f', 2));
}

double CamStudioDialog::readSliderValue(QSlider *slider, double minVal, double maxVal) const {
    if (!slider) return minVal;
    double norm = static_cast<double>(slider->value()) / 200.0;
    return minVal + norm * (maxVal - minVal);
}

void CamStudioDialog::loadParamsIntoSliders(const CamStyleParams &p) {
    updatingSliders = true;
    setSliderRowValue(skinSlider, skinVal, p.skinSmooth, 0.0, 1.0);
    setSliderRowValue(glowSlider, glowVal, p.glow, 0.0, 1.0);
    setSliderRowValue(brightSlider, brightVal, p.brightness, -0.5, 0.5);
    setSliderRowValue(contrastSlider, contrastVal, p.contrast, 0.5, 2.0);
    setSliderRowValue(satSlider, satVal, p.saturation, 0.0, 2.0);
    setSliderRowValue(tempSlider, tempVal, p.temperature, -1.0, 1.0);
    setSliderRowValue(tintSlider, tintVal, p.tint, -1.0, 1.0);
    setSliderRowValue(vigSlider, vigVal, p.vignette, 0.0, 1.0);
    setSliderRowValue(grainSlider, grainVal, p.grain, 0.0, 1.0);
    setSliderRowValue(splitSlider, splitVal, p.splitTone, 0.0, 1.0);
    updatingSliders = false;
}

CamStyleParams CamStudioDialog::collectParamsFromSliders() const {
    CamStyleParams p = currentParams;
    p.skinSmooth = readSliderValue(skinSlider, 0.0, 1.0);
    p.glow = readSliderValue(glowSlider, 0.0, 1.0);
    p.brightness = readSliderValue(brightSlider, -0.5, 0.5);
    p.contrast = readSliderValue(contrastSlider, 0.5, 2.0);
    p.saturation = readSliderValue(satSlider, 0.0, 2.0);
    p.temperature = readSliderValue(tempSlider, -1.0, 1.0);
    p.tint = readSliderValue(tintSlider, -1.0, 1.0);
    p.vignette = readSliderValue(vigSlider, 0.0, 1.0);
    p.grain = readSliderValue(grainSlider, 0.0, 1.0);
    p.splitTone = readSliderValue(splitSlider, 0.0, 1.0);
    p.clamp();
    return p;
}

void CamStudioDialog::onSliderChanged() {
    if (updatingSliders) return;
    currentParams = collectParamsFromSliders();

    skinVal->setText(QString::number(currentParams.skinSmooth, 'f', 2));
    glowVal->setText(QString::number(currentParams.glow, 'f', 2));
    brightVal->setText(QString::number(currentParams.brightness, 'f', 2));
    contrastVal->setText(QString::number(currentParams.contrast, 'f', 2));
    satVal->setText(QString::number(currentParams.saturation, 'f', 2));
    tempVal->setText(QString::number(currentParams.temperature, 'f', 2));
    tintVal->setText(QString::number(currentParams.tint, 'f', 2));
    vigVal->setText(QString::number(currentParams.vignette, 'f', 2));
    grainVal->setText(QString::number(currentParams.grain, 'f', 2));
    splitVal->setText(QString::number(currentParams.splitTone, 'f', 2));

    obs_source_t *target = currentTargetFilter();
    if (target) {
        applyStyleToCamFilter(target, currentParams);
    }
}

void CamStudioDialog::onGenerateAiClicked() {
    if (!CamAiClient::instance().isConfigured()) {
        onConfigureAiClicked();
        if (!CamAiClient::instance().isConfigured()) return;
    }

    QString prompt = promptEdit->text().trimmed();
    if (prompt.isEmpty()) {
        aiStatusLabel->setText(tr("Digite uma descrição ou clique em uma sugestão acima."));
        aiStatusLabel->setStyleSheet("color: #fbbf24; font-size: 11px;");
        return;
    }

    generateAiBtn->setEnabled(false);
    generateAiBtn->setText(tr("Gerando filtro..."));
    aiStatusLabel->setText(tr("A IA está calibrando cores, luz e clima para você..."));
    aiStatusLabel->setStyleSheet("color: #abb2bf; font-size: 11px;");

    CamAiClient::instance().generateFilterFromPrompt(prompt);
}

void CamStudioDialog::onConfigureAiClicked() {
    CamAiSettingsDialog dlg(this);
    if (dlg.exec() == QDialog::Accepted) {
        aiProviderBadge->setText(CamAiClient::instance().currentProviderDisplay());
    }
}

void CamStudioDialog::onSavePresetClicked() {
    bool ok = false;
    QString defaultName = currentParams.name.isEmpty() ? tr("Meu Look Customizado") : currentParams.name;
    QString name = QInputDialog::getText(this, tr("Salvar Preset"), tr("Nome do preset:"), QLineEdit::Normal, defaultName, &ok);
    if (!ok || name.trimmed().isEmpty()) return;

    CamStyleParams p = collectParamsFromSliders();
    if (p.isBuiltIn || p.id.isEmpty() || p.id == "custom") {
        p.id.clear(); // force new custom ID
    }
    p.name = name.trimmed();
    p.isBuiltIn = false;
    CamPresetManager::instance().addOrUpdateCustomPreset(p);
    reloadPresetsList(p.id);
}

void CamStudioDialog::onImportPresetClicked() {
    QString path = QFileDialog::getOpenFileName(this, tr("Importar Preset Steamify Cam"), QString(), tr("Preset JSON (*.json)"));
    if (path.isEmpty()) return;

    CamStyleParams imported;
    QString err;
    if (!CamPresetManager::instance().importPresetFromFile(path, imported, err)) {
        QMessageBox::warning(this, tr("Erro ao importar"), err);
        return;
    }
    CamPresetManager::instance().addOrUpdateCustomPreset(imported);
    reloadPresetsList(imported.id);
}

void CamStudioDialog::onExportPresetClicked() {
    CamStyleParams p = collectParamsFromSliders();
    QString suggested = (p.name.isEmpty() ? "steamify-cam-preset" : p.name).replace(' ', '_') + ".json";
    QString path = QFileDialog::getSaveFileName(this, tr("Exportar Preset"), suggested, tr("Preset JSON (*.json)"));
    if (path.isEmpty()) return;

    if (!CamPresetManager::instance().exportPresetToFile(p, path)) {
        QMessageBox::warning(this, tr("Erro ao exportar"), tr("Não foi possível salvar o arquivo."));
    }
}

void CamStudioDialog::onDeletePresetClicked() {
    if (!presetsList || presetsList->currentRow() < 0) return;
    QString id = presetsList->currentItem()->data(Qt::UserRole).toString();
    if (CamPresetManager::instance().deleteCustomPreset(id)) {
        reloadPresetsList();
    }
}

void CamStudioDialog::onApplyToFilterClicked() {
    obs_source_t *target = currentTargetFilter();
    if (!target) {
        QMessageBox::information(this, tr("Nenhum filtro ativo"),
            tr("Adicione primeiro o filtro 'Steamify Cam — Visual & Cor' na sua fonte da Webcam no OBS."));
        return;
    }
    currentParams = collectParamsFromSliders();
    applyStyleToCamFilter(target, currentParams);
}

} // namespace SteamifyCam
