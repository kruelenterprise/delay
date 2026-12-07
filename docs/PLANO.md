# CHRONOS DELAY — plano de integração e estado

Fonte: `docs/ED_AUDIO_CHRONOS_MD.md` (v1.0). Regra do dono: nada é "pronto" sem compilar E testar; o que não foi medido é dito.

## Como os pedais entram no PEDAL BOARD
Cada pedal vive num repositório próprio, entra no `pedalboard` como submódulo (`external/<nome>`) e um adaptador `Source/Board/<Nome>Pedal.h` o liga à cadeia (`Pedal.h`: parâmetros por id, `process(l, r, n)`, bypass, blob de estado). CHRONOS segue o mesmo caminho: núcleo aqui (`Source/Chronos/`), adaptador no pedalboard (fase 2).
O gravador compartilhado PRISM/AETHER (repositório `chorus`) será reutilizado na tela MAIN (fase 2).

## Estado atual — núcleo DSP, sessão, presets, UI de 8 telas e integração no Pedal Board prontos e testados no Linux; plugin AU/VST3/AUv3 NÃO
Testes (Linux x86-64): `test_chronos` 173, `test_modules` 45, `test_modes` 35, `test_session` 50 verificações; `chronos_test_ui` 34 verificações de interação (sob xvfb). 0 falhas. As três primeiras também limpas com AddressSanitizer + UBSan.

Implementado e testado:
- **30 modos** (`Engine.h`, tabela `ModeSpec`: configurações sobre módulos compartilhados, não 30 cópias). Medido: shimmer (2º eco sobe 1 oitava, 1º fica em 1 kHz), harmônico (+7 st), reverso (par de cliques invertido, espaçamento de 100 ms), freeze/infinite (energia a 12 s entre 0,3x e 2x da de 2 s), espectral (6 bandas, cada uma no seu tempo), dual (L 100 ms / R 150 ms), ratio, slapback (limitado a 200 ms e feedback ≤ 20%), vintage digital (8 bits = ~128 níveis em meia escala), difuso (pico menor, energia conservada), ducking, MultiTap (32 taps), padrão rítmico, euclidiano E(3,8), sequenciador, Time Morph A→B.
- **Processor v2**: roteamentos Parallel/Series/Cross/Split; válvula com oversampling 1/2/4/8x (só quando drive>0; latência reportada e dry/wet alinhados, medido); Time Morph (A·(B/A)^m); tempo host/manual/tap (`tapTempo`); Freeze/Infinite/Bass protect; spillover; Echo Evolution (curvas) nos taps e valor final no laço.
- **Estabilidade** (medida: 30 modos × 4 roteamentos × Q 0,707 e 12, fb 95% + cross 95% nos dois engines, ruído forte e 8 s de silêncio): saída limitada, sem NaN e cauda decrescente (Infinite excluído). A norma da matriz inclui o pico dos filtros (Q), o laço por banda e a soma dos ganhos no espectral, e a soma dos ganhos das cabeças nos modos de cabeça/tambor. Dois defeitos reais foram achados e corrigidos por esses testes (Spectral+Cross crescia; tambor de 4 cabeças oscilava).
- **TapBank v2 + Sequencer**: até 32 taps no total da instância (sinaliza `tapsCapped`), destino A/B/A+B, pool de 4 vozes de pitch por engine, filtros/saturação por tap, probabilidade por ciclo, Echo Evolution Matrix (6 curvas), swing/humanize/seed, modos de reprodução (frente/trás/ping-pong/aleatório), mudanças aplicadas na fronteira do ciclo.
- Zero alocações em `process()` nos 30 modos com taps/sequenciador/evolução/válvula ativos (contador global de `operator new`); determinismo bit a bit entre instâncias; PANIC com rampa e limpeza em etapas.

Aproximações conhecidas (ditas, não escondidas):
- Mudança de tempo desliza o pitch (sem crossfade de duas cabeças); glitch usa fade curto, não crossfade sobreposto.
- A evolução no laço do engine entra como o valor FINAL da curva; nos taps usa a curva inteira.
- Feedback de modos multi-cabeça é reduzido automaticamente para manter a soma dos ganhos estável (tambor: máximo efetivo ~47% com 4 cabeças).
- Modos 17–20 só emitem taps (sem recursão). Transient protect NÃO está implementado (não expor na UI).
- Mudança de latência da válvula (ligar/desligar drive) pode dar um clique no dry; não medido.
- Modelagem "analógica" é aproximada; nenhuma fidelidade a hardware é alegada.

Interface (`Source/ChronosApp/`, JUCE, coordenadas de referência 1672×941): cabeçalho (navegador de presets por categoria + "My presets" em disco, SAVE, undo/redo, A/B, COPY/PASTE, "…", BYPASS), 8 abas (MAIN, ENGINES, TEMPORAL, SEQUENCER, MAGNETIC, SPECTRAL, MODULATION, VALVE), barra lateral com válvula, rodapé com In/Out e medidores, tooltip em todos os controles. Tudo lê/escreve o estado real pela `Session` (undo com coalescência de 0,6 s). Gráficos são CALCULADOS do estado e rotulados assim (linha do tempo de ecos, resposta das cabeças, bandas, curva de transferência e harmônicos da válvula rodando o `ValveStage` real). Verificado por teste: todo knob (197), toggle, choice e botão de seg escreve no estado; taps, passos e curvas editáveis por mouse; preset em 1 passo de undo; abas.
Ponte com o hospedeiro: `Bridge.h` (`PedalBridge`, genérica, testada com pedal falso) leva a sessão ao pedal e assume mudanças externas sem histórico. No Pedal Board: `ChronosHost` em `ProductPanels.h` e ramo em `openEditor`; o gravador da MAIN usa o gravador da cadeia (grava DRY = entrada da cadeia e WET = saída; REPRODUZIR DRY passa pelo delay, WET como gravado).

AINDA NÃO FEITO / NÃO VERIFICADO:
- Alvos AU/VST3 (Mac) e AUv3/iOS standalone: não existem; o gravador nesses alvos precisaria de recorder próprio (hoje depende do Board).
- Arte do relógio/logotipo recortada de `Card_chronos.png` (a UI usa desenho vetorial até lá); seção "preset browser" sem busca por texto.
- Não verificado: uso com mouse/toque reais, gravador em execução com áudio real (só compilado), Mac/Windows, DAW real, CPU/memória em hardware real (a spec manda medir só em hardware real, sem inventar números).
- Sem transient protect (não exposto), e a UI avisa quando um controle só vale em certos modos.

## Próximas etapas
A. Plugin AU/VST3/AUv3 (JUCE) com gravador próprio e medição em hardware real (Mac).
B. Recorte da arte do cartão para logotipo/relógio e busca de presets.

## Pendências de decisão (dono)
- Disponibilidade comercial do nome "CHRONOS DELAY" não foi verificada (a spec manda não alegar). Antes de vender: busca de marca.
- A arte mostra "®" ao lado de ED AUDIO nas telas; a spec pede **sem** símbolo ® não autorizado. Só use se a marca estiver registrada.
