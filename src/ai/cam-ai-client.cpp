#include "cam-ai-client.hpp"
#include "../net/http-request.hpp"
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QUuid>

namespace SteamifyCam {

CamAiClient &CamAiClient::instance() {
    static CamAiClient inst;
    return inst;
}

bool CamAiClient::isConfigured() const {
    if (provider == "ollama") return !ollamaUrl.isEmpty() && !ollamaModel.isEmpty();
    if (provider == "groq") return !groqKey.isEmpty();
    if (provider == "openai") return !openAiKey.isEmpty();
    return !geminiKey.isEmpty();
}

QString CamAiClient::currentProviderDisplay() const {
    if (provider == "groq") return QString("Groq (%1)").arg(groqModel);
    if (provider == "openai") return QString("OpenAI (%1)").arg(openAiModel);
    if (provider == "ollama") return QString("Ollama Local (%1)").arg(ollamaModel);
    return QString("Google Gemini (%1)").arg(geminiModel);
}

void CamAiClient::loadConfig() {
    QFile f(steamifyCamConfigPath("ai_settings.json"));
    if (f.open(QIODevice::ReadOnly)) {
        QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
        if (doc.isObject()) {
            QJsonObject o = doc.object();
            if (o.contains("provider")) provider = o["provider"].toString("gemini");
            if (o.contains("gemini_key")) geminiKey = o["gemini_key"].toString();
            if (o.contains("gemini_model")) {
                geminiModel = o["gemini_model"].toString("gemini-3.5-flash-lite");
                if (geminiModel == "gemini-2.5-flash") geminiModel = "gemini-3.5-flash-lite";
            }
            if (o.contains("groq_key")) groqKey = o["groq_key"].toString();
            if (o.contains("groq_model")) groqModel = o["groq_model"].toString("llama-3.3-70b-versatile");
            if (o.contains("openai_key")) openAiKey = o["openai_key"].toString();
            if (o.contains("openai_model")) openAiModel = o["openai_model"].toString("gpt-4o-mini");
            if (o.contains("ollama_url")) ollamaUrl = o["ollama_url"].toString("http://localhost:11434");
            if (o.contains("ollama_model")) ollamaModel = o["ollama_model"].toString("llama3.2");
        }
    }

    // Se ainda não tiver nenhuma chave configurada no Steamify Cam, puxa automaticamente do Steamify Live
    if (geminiKey.isEmpty() && openAiKey.isEmpty() && groqKey.isEmpty()) {
        importFromSteamifyLive(false);
    }
}

static QString steamifyLiveAiConfigPath() {
    return QDir::cleanPath(steamifyCamConfigDir() + "/../steamify-live/openai_settings.json");
}

bool CamAiClient::hasSteamifyLiveConfig() const {
    return QFile::exists(steamifyLiveAiConfigPath());
}

bool CamAiClient::importFromSteamifyLive(bool overwriteExisting) {
    QFile f(steamifyLiveAiConfigPath());
    if (!f.open(QIODevice::ReadOnly)) return false;

    QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject()) return false;

    QJsonObject o = doc.object();
    QString liveProvider = o["provider"].toString("gemini").trimmed();
    QString liveGeminiKey = o["gemini_api_key"].toString().trimmed();
    QString liveGeminiModel = o["gemini_model"].toString().trimmed();
    QString liveOpenAiKey = o["openai_api_key"].toString().trimmed();
    QString liveOpenAiModel = o["openai_model"].toString().trimmed();

    // Compatibilidade com formato legado
    if (liveGeminiKey.isEmpty() && liveOpenAiKey.isEmpty() && o.contains("api_key")) {
        QString oldKey = o["api_key"].toString().trimmed();
        if (oldKey.startsWith("AIzaSy")) {
            liveProvider = "gemini";
            liveGeminiKey = oldKey;
        } else if (!oldKey.isEmpty()) {
            liveProvider = "openai";
            liveOpenAiKey = oldKey;
        }
    }

    if (liveGeminiKey.isEmpty() && liveOpenAiKey.isEmpty()) return false;

    bool changed = false;
    if (overwriteExisting || (geminiKey.isEmpty() && openAiKey.isEmpty() && groqKey.isEmpty())) {
        if (liveProvider == "openai" || liveProvider == "gemini") {
            provider = liveProvider;
            changed = true;
        }
    }
    if (!liveGeminiKey.isEmpty() && (overwriteExisting || geminiKey.isEmpty())) {
        geminiKey = liveGeminiKey;
        if (!liveGeminiModel.isEmpty() && liveGeminiModel != "gemini-2.5-flash" &&
            liveGeminiModel != "gemini-2.0-flash" && liveGeminiModel != "gemini-1.5-flash" &&
            liveGeminiModel != "gemini-1.5-pro" && liveGeminiModel != "gemini-flash-lite-latest") {
            geminiModel = liveGeminiModel;
        } else if (geminiModel.isEmpty()) {
            geminiModel = "gemini-3.5-flash-lite";
        }
        changed = true;
    }
    if (!liveOpenAiKey.isEmpty() && (overwriteExisting || openAiKey.isEmpty())) {
        openAiKey = liveOpenAiKey;
        if (!liveOpenAiModel.isEmpty()) openAiModel = liveOpenAiModel;
        changed = true;
    }

    if (changed) {
        saveConfig();
    }
    return changed;
}

void CamAiClient::saveConfig() const {
    QJsonObject o;
    o["provider"] = provider;
    o["gemini_key"] = geminiKey;
    o["gemini_model"] = geminiModel;
    o["groq_key"] = groqKey;
    o["groq_model"] = groqModel;
    o["openai_key"] = openAiKey;
    o["openai_model"] = openAiModel;
    o["ollama_url"] = ollamaUrl;
    o["ollama_model"] = ollamaModel;

    QFile f(steamifyCamConfigPath("ai_settings.json"));
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(QJsonDocument(o).toJson(QJsonDocument::Indented));
    }
}

static QString buildSystemPrompt() {
    return QString(
        "Você é um colorista profissional e diretor de fotografia criando filtros de webcam estilo Instagram/Cinema para OBS Studio.\n"
        "Dado o pedido (vibe/estilo) do usuário, responda APENAS com um objeto JSON válido (sem texto extra, sem markdown) com os seguintes campos:\n"
        "{\n"
        "  \"name\": \"Nome curto criativo do filtro (máx 32 chars)\",\n"
        "  \"description\": \"Descrição curta em 1 frase do visual gerado\",\n"
        "  \"brightness\": 0.0,        // número entre -0.5 e 0.5 (neutro: 0.0)\n"
        "  \"contrast\": 1.0,          // número entre 0.5 e 2.0 (neutro: 1.0)\n"
        "  \"saturation\": 1.0,        // número entre 0.0 (P&B) e 2.0 (neutro: 1.0)\n"
        "  \"temperature\": 0.0,       // número entre -1.0 (bem frio/azul) e 1.0 (bem quente/dourado)\n"
        "  \"tint\": 0.0,              // número entre -1.0 (verde) e 1.0 (magenta/roxo)\n"
        "  \"skin_smooth\": 0.25,      // número entre 0.0 e 1.0 (suavização de pele)\n"
        "  \"glow_amount\": 0.20,      // número entre 0.0 e 1.0 (brilho suave / bloom)\n"
        "  \"vignette_amount\": 0.25,  // número entre 0.0 e 1.0 (escurecimento nas bordas)\n"
        "  \"grain_amount\": 0.05,     // número entre 0.0 e 1.0 (grão de filme)\n"
        "  \"shadow_r\": 0.5,          // cor das sombras R (0.0 a 1.0)\n"
        "  \"shadow_g\": 0.5,          // cor das sombras G (0.0 a 1.0)\n"
        "  \"shadow_b\": 0.5,          // cor das sombras B (0.0 a 1.0)\n"
        "  \"highlight_r\": 0.5,       // cor dos realces R (0.0 a 1.0)\n"
        "  \"highlight_g\": 0.5,       // cor dos realces G (0.0 a 1.0)\n"
        "  \"highlight_b\": 0.5,       // cor dos realces B (0.0 a 1.0)\n"
        "  \"split_tone_amount\": 0.0  // intensidade do split-toning (0.0 a 1.0)\n"
        "}\n"
        "Seja criativo e expressivo nos parâmetros de cor, split-toning, vinheta e luz para corresponder fielmente ao estilo pedido, mantendo o rosto visível."
    );
}

void CamAiClient::generateFilterFromPrompt(const QString &prompt) {
    QString trimmed = prompt.trimmed();
    if (trimmed.isEmpty()) {
        emit errorOccurred(tr("Descreva o estilo de filtro desejado antes de gerar."));
        return;
    }

    if (!isConfigured()) {
        emit errorOccurred(tr("Configure um provedor de IA (Gemini, Groq, OpenAI ou Ollama Local) primeiro."));
        return;
    }

    QString sysPrompt = buildSystemPrompt();
    QString userMsg = QString("Crie um filtro de webcam com esta vibe/estilo: \"%1\"").arg(trimmed);

    if (provider == "gemini") {
        QString model = geminiModel.isEmpty() ? "gemini-3.5-flash-lite" : geminiModel;
        QUrl url(QString("https://generativelanguage.googleapis.com/v1beta/models/%1:generateContent?key=%2")
                     .arg(model, geminiKey));

        QJsonObject partSys;
        partSys["text"] = sysPrompt;
        QJsonObject sysInst;
        sysInst["parts"] = QJsonArray{partSys};

        QJsonObject partUser;
        partUser["text"] = userMsg;
        QJsonObject contentUser;
        contentUser["role"] = "user";
        contentUser["parts"] = QJsonArray{partUser};

        QJsonObject genCfg;
        genCfg["responseMimeType"] = "application/json";
        genCfg["temperature"] = 0.7;

        QJsonObject payload;
        payload["systemInstruction"] = sysInst;
        payload["contents"] = QJsonArray{contentUser};
        payload["generationConfig"] = genCfg;

        QMap<QString, QString> headers;
        headers["Content-Type"] = "application/json";

        HttpRequest::executeAsync("POST", url, headers, QJsonDocument(payload).toJson(QJsonDocument::Compact),
            [this, trimmed](const HttpResult &res) {
                if (!res.isOk()) {
                    emit errorOccurred(QString("Erro Gemini (%1): %2").arg(res.statusCode).arg(
                        res.error.isEmpty() ? QString::fromUtf8(res.body.left(250)) : res.error));
                    return;
                }
                QJsonDocument doc = QJsonDocument::fromJson(res.body);
                QJsonObject root = doc.object();
                QJsonArray candidates = root["candidates"].toArray();
                if (candidates.isEmpty()) {
                    emit errorOccurred(tr("O Gemini não retornou resposta válida."));
                    return;
                }
                QString text = candidates[0].toObject()["content"].toObject()["parts"].toArray()[0].toObject()["text"].toString();
                QJsonObject usage = root["usageMetadata"].toObject();
                int pTok = usage["promptTokenCount"].toInt();
                int cTok = usage["candidatesTokenCount"].toInt();
                parseAndEmitFilter(text, trimmed, pTok, cTok);
            });
        return;
    }

    // OpenAI-compatible endpoints: Groq, OpenAI, Ollama
    QUrl url;
    QMap<QString, QString> headers;
    headers["Content-Type"] = "application/json";
    QString model;

    if (provider == "groq") {
        url = QUrl("https://api.groq.com/openai/v1/chat/completions");
        headers["Authorization"] = QString("Bearer %1").arg(groqKey);
        model = groqModel.isEmpty() ? "llama-3.3-70b-versatile" : groqModel;
    } else if (provider == "ollama") {
        QString base = ollamaUrl.endsWith('/') ? ollamaUrl.left(ollamaUrl.size() - 1) : ollamaUrl;
        url = QUrl(base + "/v1/chat/completions");
        model = ollamaModel.isEmpty() ? "llama3.2" : ollamaModel;
    } else {
        url = QUrl("https://api.openai.com/v1/chat/completions");
        headers["Authorization"] = QString("Bearer %1").arg(openAiKey);
        model = openAiModel.isEmpty() ? "gpt-4o-mini" : openAiModel;
    }

    QJsonObject m1;
    m1["role"] = "system";
    m1["content"] = sysPrompt;
    QJsonObject m2;
    m2["role"] = "user";
    m2["content"] = userMsg;

    QJsonObject respFmt;
    respFmt["type"] = "json_object";

    QJsonObject payload;
    payload["model"] = model;
    payload["messages"] = QJsonArray{m1, m2};
    payload["temperature"] = 0.7;
    if (provider != "ollama") {
        payload["response_format"] = respFmt;
    }

    HttpRequest::executeAsync("POST", url, headers, QJsonDocument(payload).toJson(QJsonDocument::Compact),
        [this, trimmed](const HttpResult &res) {
            if (!res.isOk()) {
                emit errorOccurred(QString("Erro IA (%1): %2").arg(res.statusCode).arg(
                    res.error.isEmpty() ? QString::fromUtf8(res.body.left(250)) : res.error));
                return;
            }
            QJsonDocument doc = QJsonDocument::fromJson(res.body);
            QJsonObject root = doc.object();
            QJsonArray choices = root["choices"].toArray();
            if (choices.isEmpty()) {
                emit errorOccurred(tr("A IA não retornou nenhuma opção válida."));
                return;
            }
            QString text = choices[0].toObject()["message"].toObject()["content"].toString();
            QJsonObject usage = root["usage"].toObject();
            int pTok = usage["prompt_tokens"].toInt();
            int cTok = usage["completion_tokens"].toInt();
            parseAndEmitFilter(text, trimmed, pTok, cTok);
        });
}

void CamAiClient::parseAndEmitFilter(const QString &rawText, const QString &prompt, int pTok, int cTok) {
    QString clean = rawText.trimmed();
    if (clean.startsWith("```")) {
        int nl = clean.indexOf('\n');
        if (nl != -1) clean = clean.mid(nl + 1);
        if (clean.endsWith("```")) clean.chop(3);
        clean = clean.trimmed();
    }

    int braceStart = clean.indexOf('{');
    int braceEnd = clean.lastIndexOf('}');
    if (braceStart != -1 && braceEnd > braceStart) {
        clean = clean.mid(braceStart, braceEnd - braceStart + 1);
    }

    QJsonDocument doc = QJsonDocument::fromJson(clean.toUtf8());
    if (!doc.isObject()) {
        emit errorOccurred(tr("Não foi possível interpretar o JSON retornado pela IA."));
        return;
    }

    CamStyleParams params = CamStyleParams::fromJson(doc.object());
    params.id = "ai_" + QUuid::createUuid().toString(QUuid::WithoutBraces).left(8);
    params.isAiGenerated = true;
    params.isBuiltIn = false;
    params.promptUsed = prompt;
    if (params.name.trimmed().isEmpty()) {
        params.name = prompt.left(28).trimmed();
    }
    params.clamp();

    emit filterGenerated(params, pTok, cTok);
}

static QString extractApiErrorMsg(const HttpResult &res) {
    if (!res.error.isEmpty()) return res.error;
    QJsonDocument doc = QJsonDocument::fromJson(res.body);
    if (doc.isObject()) {
        QJsonObject errObj = doc.object()["error"].toObject();
        if (!errObj.isEmpty() && errObj.contains("message")) {
            return errObj["message"].toString();
        }
    }
    return QString::fromUtf8(res.body.left(200));
}

void CamAiClient::testConnection(const QString &prov, const QString &keyOrUrl, const QString &model,
                                 std::function<void(bool ok, const QString &message)> callback) {
    QString trimmedKeyOrUrl = keyOrUrl.trimmed();
    QString trimmedModel = model.trimmed();

    if (trimmedKeyOrUrl.isEmpty()) {
        if (callback) callback(false, prov == "ollama" ? tr("Informe a URL do Ollama.") : tr("Informe a chave API antes de testar."));
        return;
    }

    if (prov == "ollama") {
        QString base = trimmedKeyOrUrl.endsWith('/') ? trimmedKeyOrUrl.left(trimmedKeyOrUrl.size() - 1) : trimmedKeyOrUrl;
        QUrl url(base + "/api/tags");
        HttpRequest::executeAsync("GET", url, {}, {}, [callback, trimmedModel](const HttpResult &res) {
            if (!res.isOk()) {
                if (callback) callback(false, QString("Erro Ollama (%1): %2").arg(res.statusCode).arg(extractApiErrorMsg(res)));
                return;
            }
            QJsonDocument doc = QJsonDocument::fromJson(res.body);
            QJsonArray models = doc.object()["models"].toArray();
            bool hasModel = false;
            QStringList available;
            for (const QJsonValue &m : models) {
                QString n = m.toObject()["name"].toString();
                available << n;
                if (n == trimmedModel || n.startsWith(trimmedModel + ":")) hasModel = true;
            }
            if (models.isEmpty()) {
                if (callback) callback(true, tr("Ollama conectado, mas nenhum modelo instalado encontrado."));
            } else if (!hasModel && !trimmedModel.isEmpty()) {
                if (callback) callback(false, tr("Ollama online, mas modelo '%1' não encontrado (disponíveis: %2).")
                    .arg(trimmedModel, available.join(", ")));
            } else {
                if (callback) callback(true, tr("Conexão OK! Ollama pronto com '%1'.").arg(trimmedModel));
            }
        });
        return;
    }

    if (prov == "gemini") {
        QString m = trimmedModel.isEmpty() ? "gemini-3.5-flash-lite" : trimmedModel;
        QUrl url(QString("https://generativelanguage.googleapis.com/v1beta/models/%1:generateContent?key=%2").arg(m, trimmedKeyOrUrl));
        QJsonObject part;
        part["text"] = "Reply with OK";
        QJsonObject content;
        content["role"] = "user";
        content["parts"] = QJsonArray{part};
        QJsonObject cfg;
        cfg["maxOutputTokens"] = 8;
        QJsonObject payload;
        payload["contents"] = QJsonArray{content};
        payload["generationConfig"] = cfg;

        QMap<QString, QString> headers;
        headers["Content-Type"] = "application/json";

        HttpRequest::executeAsync("POST", url, headers, QJsonDocument(payload).toJson(QJsonDocument::Compact),
            [callback, m](const HttpResult &res) {
                if (!res.isOk()) {
                    if (callback) callback(false, QString("Erro Gemini (%1): %2").arg(res.statusCode).arg(extractApiErrorMsg(res)));
                    return;
                }
                if (callback) callback(true, tr("Conexão OK! Gemini (%1) respondeu normalmente.").arg(m));
            });
        return;
    }

    // Groq / OpenAI
    QUrl url = (prov == "groq")
        ? QUrl("https://api.groq.com/openai/v1/chat/completions")
        : QUrl("https://api.openai.com/v1/chat/completions");
    QString m = trimmedModel.isEmpty() ? (prov == "groq" ? "llama-3.3-70b-versatile" : "gpt-4o-mini") : trimmedModel;
    QString provLabel = (prov == "groq") ? "Groq" : "OpenAI";

    QJsonObject msg;
    msg["role"] = "user";
    msg["content"] = "Reply OK";
    QJsonObject payload;
    payload["model"] = m;
    payload["messages"] = QJsonArray{msg};
    payload["max_tokens"] = 5;

    QMap<QString, QString> headers;
    headers["Content-Type"] = "application/json";
    headers["Authorization"] = QString("Bearer %1").arg(trimmedKeyOrUrl);

    HttpRequest::executeAsync("POST", url, headers, QJsonDocument(payload).toJson(QJsonDocument::Compact),
        [callback, provLabel, m](const HttpResult &res) {
            if (!res.isOk()) {
                if (callback) callback(false, QString("Erro %1 (%2): %3").arg(provLabel).arg(res.statusCode).arg(extractApiErrorMsg(res)));
                return;
            }
            if (callback) callback(true, tr("Conexão OK! %1 (%2) respondeu normalmente.").arg(provLabel, m));
        });
}

} // namespace SteamifyCam
