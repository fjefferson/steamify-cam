#pragma once

#include <QObject>
#include <QString>
#include <functional>
#include "../presets/cam-presets.hpp"

namespace SteamifyCam {

class CamAiClient : public QObject {
    Q_OBJECT

public:
    static CamAiClient &instance();

    // Provedores suportados (herdados exclusivamente do Steamify Live): "gemini", "openai"
    const QString &getProvider() const { return provider; }
    const QString &getGeminiModel() const { return geminiModel; }
    const QString &getOpenAiModel() const { return openAiModel; }

    bool isConfigured() const;
    QString currentProviderDisplay() const;

    void generateFilterFromPrompt(const QString &prompt);
    void loadConfig();

signals:
    void filterGenerated(const SteamifyCam::CamStyleParams &preset, int promptTokens, int completionTokens);
    void errorOccurred(const QString &error);

private:
    CamAiClient() { loadConfig(); }
    ~CamAiClient() override = default;
    CamAiClient(const CamAiClient &) = delete;
    CamAiClient &operator=(const CamAiClient &) = delete;

    void parseAndEmitFilter(const QString &rawText, const QString &prompt, int pTok, int cTok);

    QString provider = "gemini";
    QString geminiKey;
    QString geminiModel = "gemini-3.5-flash-lite";
    QString openAiKey;
    QString openAiModel = "gpt-4o-mini";
};

} // namespace SteamifyCam
