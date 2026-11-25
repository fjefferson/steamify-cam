# 📷 Steamify Cam — Roadmap do Produto

Plugin nativo para **OBS Studio** com filtros de webcam estilo Instagram, efeitos modulares empilháveis e **IA local/generativa** rodando direto na GPU.

## 🎯 Princípios de Design
* **100% Independente & Nativo (C++20 / libobs / GPU Shaders):** Sem câmera virtual externa consumindo RAM ou adicionando latência.
* **Filtros Empilháveis Sem Limite:** O streamer adiciona quantos filtros quiser na webcam, na ordem que preferir, ligando/desligando ou combinando efeitos livremente.
* **IA Sob Demanda:** Modelos locais rodam via **ONNX Runtime + DirectML** (NVIDIA, AMD e Intel) apenas quando o módulo correspondente está ativo, com cache compartilhado por frame quando vários filtros usam os mesmos pontos do rosto.

---

## 🗺️ Fases de Desenvolvimento

### 🚀 v0.1.0 — Fundação & Motor Visual GPU (Entregue)
- [x] Repositório e build standalone (`steamify-cam.dll`) para OBS Studio.
- [x] Filtro nativo empilhável **`Steamify Cam — Visual & Cor`** rodando 100% na GPU (`.effect`).
- [x] **Motor de Beleza & Estética:**
  - Suavização de pele inteligente (*bilateral filter* preservando bordas dos olhos/boca).
  - Glow suave estilo Instagram (*soft highlight bloom*).
  - Temperatura, matiz, brilho, contraste, saturação, split-toning (sombras/luzes), vinheta e grão de filme animado.
- [x] **Presets Prontos:** *Natural Glow*, *Golden Hour*, *Cinema Teal & Orange*, *Cyber Neon*, *P&B Dramático*, *Retro Filme 90s*, *Terror / Sombrio*.

### 🪄 v0.2.0 — IA Generativa ("Vibe Prompt") & Estúdio de Presets (Entregue)
- [x] **Criador de Filtros por Texto (IA):** O usuário digita *"clima de filme de terror anos 80 azulado"* e a IA (Gemini, Groq, OpenAI ou Ollama Local) gera os parâmetros do shader automaticamente e aplica ao vivo.
- [x] **Janela Visual de Presets & Medidor de GPU (`ms`):** Editor moderno Qt6 acessível via botão no filtro ou menu *Ferramentas*, com importação/exportação JSON e medidor de tempo real de GPU (`gs_timer_t`) e CPU por filtro.

### 🎬 v0.3.0 — IA de Fundo & Câmera Inteligente (ONNX Runtime + DirectML)
- [ ] **Filtro `Steamify Cam — Modo Retrato / Fundo (IA)`:**
  - Segmentação de pessoa em tempo real sem chroma key (*RobustVideoMatting* / *Selfie Segmentation*).
  - Desfoque estilo lente DSLR (Bokeh ajustável), substituição por imagem/vídeo ou recorte transparente sobre gameplay.
- [ ] **Filtro `Steamify Cam — Auto-Framing (IA)`:** Zoom e enquadramento suave seguindo o streamer automaticamente.

### 😎 v0.4.0 — IA Facial (Face Mesh 468 Pontos, Beleza Seletiva & AR)
- [ ] **Cache Compartilhado por Frame:** Múltiplos filtros na mesma webcam reutilizam a mesma inferência facial do frame.
- [ ] **Beleza com Máscara Facial:** Suavização aplicada apenas na pele e iluminação direcional no rosto (*Face Relight*).
- [ ] **Filtro `Steamify Cam — Acessórios & Máscaras AR`:** Óculos, chapéus, máscaras e distorções engraçadas acompanhando rotação 3D da cabeça e boca/olhos.

### 🙌 v0.5.0 — Reações por Gestos, Estilo Anime & Gatilhos
- [ ] **Reações Automáticas por Expressões e Gestos:** Sorriso, boca aberta, piscada, joinha 👍 e coração 🫶 disparando efeitos visuais na tela.
- [ ] **Filtro `Steamify Cam — Estilo Anime / Cartoon (IA)`:** Transferência de estilo em tempo real na GPU.
- [ ] **Correção Sutil de Olhar (*Eye Contact*):** Ajuste natural de olhar para a câmera.
- [ ] **Gerador de Fundos Virtuais por Prompt (IA).**
