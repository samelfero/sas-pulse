# Sa's Pulse

[Português](#português) · [English](#english) · [MIT](LICENSE)

![Sa's Pulse on Windows](docs/pulse.png)

## Português

Monitor portátil para Windows x64 com duas versões em C++ e Rust. Escolha uma delas para acompanhar CPU, frequência, memória, discos, rede e GPU. Os gráficos mostram as últimas 58 amostras. O painel atualiza uma vez por segundo e pausa a coleta quando minimizado.

**Este projeto foi desenvolvido com ajuda de inteligência artificial (OpenAI Codex).**

### Como usar

Baixe um dos executáveis em [Releases](https://github.com/samelfero/sas-pulse/releases) e abra-o diretamente. Arraste o painel para mover, use as bordas para redimensionar e clique com o botão direito para abrir o menu. O duplo clique maximiza ou restaura a janela. Esc fecha o programa.

A janela abre com 200 × 350 pixels lógicos. A largura varia de 180 a 250 e a altura vai de 300 até a área útil do monitor. As métricas disponíveis dependem do hardware e dos drivers.

### Temperatura opcional

Clique com o botão direito no painel e marque **Temperatura**. A opção começa desativada a cada abertura. O painel consulta os sensores em segundo plano a cada cinco segundos. As leituras aparecem em vermelho, ao lado do uso de cada componente. As zonas ACPI ficam no fim da lista porque não identificam necessariamente a CPU ou a GPU.

Os discos usam os contadores de confiabilidade do Windows e a GPU depende do driver. Para a CPU, abra o LibreHardwareMonitor antes de ativar a opção. O painel procura o sensor **CPU Package** via WMI. Se a leitura estiver indisponível, o valor fica oculto. As duas versões incorporam o mesmo módulo de sensores em C++.

### Como compilar

Instale o Visual Studio 2022 Build Tools com desenvolvimento para desktop em C++ e o SDK do Windows. Para Rust, instale também a ferramenta Rust estável para x64 MSVC. Na raiz do projeto, execute um dos comandos abaixo no PowerShell. Cada script grava o executável na pasta da respectiva linguagem.

- C++ — `& '.\C++\compilar.cmd'`
- Rust — `& '.\Rust\compilar.cmd'`

### Uso de recursos

Com a temperatura ativada, um teste de oito segundos registrou 2,85 MiB de memória privada no C++ e 2,65 MiB no Rust. A memória residente foi de 16,73 e 18,39 MiB, respectivamente. A amostra é curta para comparar CPU, e o Windows não informou o uso de GPU por processo.

## English

A portable Windows x64 monitor with C++ and Rust builds. Choose either one to track CPU usage and frequency, memory, disks, network traffic and GPU activity. Charts show the last 58 samples. The panel updates once a second and pauses sampling while minimized.

**This project was developed with the assistance of artificial intelligence (OpenAI Codex).**

### Getting started

Download either executable from [Releases](https://github.com/samelfero/sas-pulse/releases) and run it directly. Drag to move, resize from the edges and right-click for the menu. Double-click to maximize or restore. Press Esc to exit.

The window opens at 200 × 350 logical pixels. Width ranges from 180 to 250 and height from 300 to the available monitor work area. Available metrics depend on hardware and drivers.

### Optional temperatures

Right-click the panel and select **Temperatura**. This option starts off each time you launch the app. The panel polls sensors in the background every five seconds. Readings appear in red next to component usage. ACPI zones appear below the charts because they do not necessarily correspond to the CPU or GPU.

Disk readings use Windows reliability counters. GPU readings depend on driver support. For CPU readings, start LibreHardwareMonitor before enabling the option. The panel looks for **CPU Package** through WMI. Unavailable readings are hidden. Both builds include the same C++ sensor module.

### Building

Install Visual Studio 2022 Build Tools with Desktop development with C++ and the Windows SDK. For Rust, also install the stable x64 MSVC Rust toolchain. Run either command from the project root in PowerShell. Each script writes its executable to the corresponding language folder.

- C++ — `& '.\C++\compilar.cmd'`
- Rust — `& '.\Rust\compilar.cmd'`

### Resource usage

With temperatures enabled, an eight-second sample measured 2.85 MiB of private memory for C++ and 2.65 MiB for Rust. Resident memory was 16.73 and 18.39 MiB respectively. The sample was too short for a CPU comparison, and Windows did not report per-process GPU usage.
