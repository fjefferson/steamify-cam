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

    // Provedores suportados: "gemini", "groq", "openai", "ollama"
    const QString &getProvider() const { return provider; }
    void setProvider(const QString &p) { provider = p.trimmed(); saveConfig(); }

    const QString &getGeminiKey() const { return geminiKey; }
    void setGeminiKey(const QString &k) { geminiKey = k.trimmed(); saveConfig(); }
    const QString &getGeminiModel() const { return geminiModel; }
    void setGeminiModel(const QString &m) { geminiModel = m.trimmed(); saveConfig(); }

    const QString &getGroqKey() const { return groqKey; }
    void setGroqKey(const QString &k) { groqKey = k.trimmed(); saveConfig(); }
    const QString &getGroqModel() const { return groqModel; }
    void setGroqModel(const QString &m) { groqModel = m.trimmed(); saveConfig(); }

    const QString &getOpenAiKey() const { return openAiKey; }
    void setOpenAiKey(const QString &k) { openAiKey = k.trimmed(); saveConfig(); }
    const QString &getOpenAiModel() const { return openAiModel; }
    void setOpenAiModel(const QString &m) { openAiModel = m.trimmed(); saveConfig(); }

    const QString &getOllamaUrl() const { return ollamaUrl; }
    void setOllamaUrl(const QString &u) { ollamaUrl = u.trimmed(); saveConfig(); }
    const QString &getOllamaModel() const { return ollamaModel; }
    void setOllamaModel(const QString &m) { ollamaModel = m.trimmed(); saveConfig(); }

    bool isConfigured() const;
    QString currentProviderDisplay() const;

    void generateFilterFromPrompt(const QString &prompt);
    void testConnection(const QString &prov, const QString &keyOrUrl, const QString &model,
                        std::function<void(bool ok, const QString &message)> callback);

    void loadConfig();
    void saveConfig() const;
    bool hasSteamifyLiveConfig() const;
    bool importFromSteamifyLive(bool overwriteExisting = false);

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
    QString groqKey;
    QString groqModel = "llama-3.3-70b-versatile";
    QString openAiKey;
    QString openAiModel = "gpt-4o-mini";
    QString ollamaUrl = "http://localhost:11434";
    QString ollamaModel = "llama3.2";
};

} // namespace SteamifyCam
