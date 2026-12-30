# Sa's Pulse

[Português](#português) · [English](#english) · [MIT](LICENSE)

![Sa's Pulse on Windows](docs/pulse.png)

## Português

Monitor portátil para Windows x64 com duas implementações independentes em C++ e Rust. Escolha uma delas para acompanhar CPU, frequência, memória, discos, rede e GPU. Os gráficos mostram as últimas 58 amostras. O painel atualiza uma vez por segundo e pausa a coleta quando minimizado.

**Este projeto foi desenvolvido com ajuda de inteligência artificial (OpenAI Codex).**

### Como usar

Baixe um dos executáveis em [Releases](https://github.com/samelfero/sas-pulse/releases) e abra-o diretamente. Arraste o painel para mover, use as bordas para redimensionar e clique com o botão direito para abrir o menu. O duplo clique maximiza ou restaura a janela. Esc fecha o programa.

A janela abre com 200 × 350 pixels lógicos. A largura varia de 180 a 250 e a altura vai de 300 até a área útil do monitor. As métricas disponíveis dependem do hardware e dos drivers.

### Como compilar

Instale o Visual Studio 2022 Build Tools com desenvolvimento para desktop em C++ e o SDK do Windows. Para Rust, instale também a ferramenta Rust estável para x64 MSVC. Na raiz do projeto, execute um dos comandos abaixo no PowerShell. Cada script grava o executável na pasta da respectiva linguagem.

- C++ — `& '.\C++\compilar.cmd'`
- Rust — `& '.\Rust\compilar.cmd'`

### Uso de recursos

Em um teste curto com o painel visível, o processo C++ usou 2,36 MiB de memória privada e 0,18% de um núcleo. O Rust usou 1,98 MiB e 0,39%. A memória residente foi de 14,61 e 14,00 MiB, respectivamente. O uso de GPU por processo ficou indisponível. Os números variam conforme o sistema e a carga.

## English

A portable Windows x64 monitor with independent C++ and Rust implementations. Choose either one to track CPU usage and frequency, memory, disks, network traffic and GPU activity. Charts show the last 58 samples. The panel updates once a second and pauses sampling while minimized.

**This project was developed with the assistance of artificial intelligence (OpenAI Codex).**

### Getting started

Download either executable from [Releases](https://github.com/samelfero/sas-pulse/releases) and run it directly. Drag to move, resize from the edges and right-click for the menu. Double-click to maximize or restore. Press Esc to exit.

The window opens at 200 × 350 logical pixels. Width ranges from 180 to 250 and height from 300 to the available monitor work area. Available metrics depend on hardware and drivers.

### Building

Install Visual Studio 2022 Build Tools with Desktop development with C++ and the Windows SDK. For Rust, also install the stable x64 MSVC Rust toolchain. Run either command from the project root in PowerShell. Each script writes its executable to the corresponding language folder.

- C++ — `& '.\C++\compilar.cmd'`
- Rust — `& '.\Rust\compilar.cmd'`

### Resource usage

In a short test with the panel visible, C++ used 2.36 MiB of private memory and 0.18% of one CPU core. Rust used 1.98 MiB and 0.39%. Resident memory was 14.61 and 14.00 MiB respectively. Per-process GPU usage was unavailable. Results vary by system and workload.
