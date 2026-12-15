# FreeRTOS SMP na Raspberry Pi Pico 2 W

**Português** | [English](README.md)

Projeto em C com **FreeRTOS SMP** na Raspberry Pi Pico 2 W (RP2350), explorando multitarefa, afinidade de núcleo (*Core Affinity*) e sincronização entre tarefas.

<img src="images/Hardware_setup.jpeg" alt="PicoProbe e Pico 2 W conectadas para desenvolvimento" width="420">

## Implementação

A aplicação utiliza três tarefas:

| Tarefa | Núcleo | Função |
|---|---|---|
| Counter Task 0 | Core 0 | Conta execuções da tarefa a cada 1 ms |
| Counter Task 1 | Core 1 | Conta execuções da tarefa a cada 1 ms |
| LED Task | Core 0 | Pisca o LED integrado |

Cada tarefa é executada em intervalos de 1 ms e envia seu próprio contador de execuções pela UART. O contador avança uma vez por iteração; o valor não é lido de um timer de hardware. O acesso à UART é protegido por mutex.

## Requisitos

**Software**
- Ubuntu/Debian
- Visual Studio Code
- Git, CMake e Ninja
- GNU Arm Embedded Toolchain
- OpenOCD com suporte ao RP2350
- gdb-multiarch (ou arm-none-eabi-gdb)
- Extensão Cortex-Debug no VS Code

O Pico SDK e o FreeRTOS Kernel são obtidos como submódulos.

**Hardware:**
- Raspberry Pi Pico (RP2040), como PicoProbe;
- Raspberry Pi Pico 2 W (RP2350), como placa-alvo;
- Cabo USB de dados e fios para SWD, UART e GND.

A placa-alvo pode ser alimentada por USB ou pela saída VSYS da PicoProbe. Não utilize as duas fontes simultaneamente.

**Opcional:** [case impresso em 3D para a PicoProbe](https://www.thingiverse.com/thing:5566804).

## 1. Gravar o firmware da PicoProbe

Na página oficial de [releases do Debug Probe](https://github.com/raspberrypi/debugprobe/releases/latest), escolha o arquivo conforme a placa usada **como probe**:

| Placa usada como probe | Firmware |
| --- | --- |
| Raspberry Pi Pico de primeira geração (RP2040) | `debugprobe_on_pico.uf2` |
| Raspberry Pi Pico 2 (RP2350) | `debugprobe_on_pico2.uf2` |
| Raspberry Pi Debug Probe oficial | `debugprobe.uf2` |

Neste guia, a probe é uma **Pico 1** e o firmware correto para ela é `debugprobe_on_pico.uf2`.

1. Desconecte a Pico 1.
2. Mantenha **BOOTSEL** pressionado e conecte a Pico 1 ao computador.
3. Copie `debugprobe_on_pico.uf2` para a unidade `RPI-RP2`.
4. Após reiniciar, a Pico 1 oferece CMSIS-DAP para SWD e uma interface serial USB-UART.

## 2. Conectar as placas

A placa Pico W à direita representa a Pico 2 W, pois ambas possuem a mesma pinagem.

<img src="images/wiring.png" alt="Diagrama de ligações entre PicoProbe e Pico 2 W" width="720">

| Finalidade | Pino da probe | Pino do alvo | Ligação |
| --- | --- | --- | --- |
| Clock SWD | GP2, pino físico 4 | SWCLK no header DEBUG | Probe GP2 → alvo SWCLK |
| Dados SWD | GP3, pino físico 5 | SWDIO no header DEBUG | Probe GP3 → alvo SWDIO |
| Terra comum | GND, pino físico 38 | GND no header DEBUG | Probe GND → alvo GND |
| UART TX da probe → RX do alvo | GP4, pino físico 6 | GP1/UART0 RX, pino físico 2 | Entrada opcional no alvo |
| UART TX do alvo → RX da probe | GP5, pino físico 7 | GP0/UART0 TX, pino físico 1 | Necessária para os logs |
| Alimentação VSYS | VSYS, pino físico 39 | VSYS, pino físico 39 | Alimentação opcional do alvo |

## 3. Setup do ambiente

Os scripts usam Bash, CMake, Ninja e ferramentas GNU Arm Embedded. Os comandos abaixo são para Ubuntu/Debian:

```bash
sudo apt update
sudo apt install -y build-essential cmake ninja-build git \
  gcc-arm-none-eabi libnewlib-arm-none-eabi \
  libstdc++-arm-none-eabi-newlib libusb-1.0-0-dev gdb-multiarch
```

Clone o repositório e inicialize os submódulos Pico SDK e FreeRTOS Kernel:

```bash
git clone https://github.com/david-embedded-dev/pico2w-freertos-smp.git
cd pico2w-freertos-smp
git submodule update --init --recursive
```

## 4. Instalar OpenOCD com suporte a RP2350

O OpenOCD instalado precisa fornecer estes dois arquivos:

- `interface/cmsis-dap.cfg`
- `target/rp2350.cfg`

Pacotes antigos das distribuições podem não suportar o RP2350. Por isso, recomenda-se compilar o fork do OpenOCD mantido pela Raspberry Pi.

Instale as dependências:
```bash
sudo apt install -y autoconf libtool pkg-config libusb-1.0-0-dev libhidapi-dev
```

Clone e compile o repositório:
```bash
git clone --recurse-submodules https://github.com/raspberrypi/openocd.git "$HOME/raspberrypi-openocd"
(
  cd "$HOME/raspberrypi-openocd"
  ./bootstrap
  ./configure --enable-cmsis-dap
  make -j"$(nproc)"
  sudo make install
)
```

Confira a instalação:

```bash
openocd --version
test -f /usr/local/share/openocd/scripts/interface/cmsis-dap.cfg && echo "CMSIS-DAP: OK"
test -f /usr/local/share/openocd/scripts/target/rp2350.cfg && echo "RP2350: OK"
```


## 5. Compilar

Na raiz do repositório, execute:

```bash
./build.sh
```

O script realiza uma compilação limpa em modo Debug, utilizando Ninja e PICO_BOARD=pico2_w.

Os arquivos gerados ficam em build/app/:

```text
build/app/pico-freertos.elf
build/app/pico-freertos.uf2
build/app/pico-freertos.bin
```

Nota: A geração do arquivo .uf2 depende do picotool. Caso ele não esteja disponível e não possa ser baixado, utilize -DPICO_NO_PICOTOOL=1 na configuração do CMake. Nesse caso, somente ELF e BIN serão gerados.

## 6. Gravar pela PicoProbe

Na raiz do repositório, execute:

```bash
./flasher.sh
```

O script utiliza o OpenOCD e a interface CMSIS-DAP para gravar o firmware na placa Pico 2 W via PicoProbe. Ao final, reinicia o dispositivo.

## 7. Monitor serial

Para visualizar os logs, instale a extensão Serial Monitor no VS Code ou utilize outro terminal serial.

Configure a conexão:

Porta: CDC/UART da PicoProbe (geralmente /dev/ttyACM0 no Linux).

Baud rate: 250000.

Formato: 8N1.

Importante: A USB serial da Pico 2 W está desabilitada neste firmware. Utilize a porta da PicoProbe, não a do alvo.

Saída esperada:

O formato serial é `c<núcleo>:<contador>`, por exemplo `c0:123` e `c1:123`. Cada tarefa mantém seu próprio contador de execuções, incrementado a cada iteração de 1 ms. As linhas podem chegar com uma pequena diferença porque as tarefas e a UART são escalonadas independentemente.

<img src="images/Output.png" alt="Saída serial mostrando contadores nos dois núcleos" width="720">

## 8. Debug

 Para debugar são necessários uma PicoProbe (ou outra sonda CMSIS-DAP), OpenOCD com suporte a RP2350 e gdb-multiarch e a extensão de depuração do VS Code Cortex-Debug.

Em **Run and Debug**, selecione **Pico 2 W via Pico Probe** e clique em iniciar, insira breakpoints e teste, a saída esperada é mostrada abaixo:
<p align="center">
  <img src="images/debug-vscode.png" alt="VS Code pausado em um breakpoint, com os controles do depurador e os logs UART do FreeRTOS no Serial Monitor" width="900">
</p>

*Depuração da Pico 2 W via PicoProbe no VS Code.*


## Continue desenvolvendo

- Explore a criação de tarefas em `app/src/main.c`.
- Consulte `config/FreeRTOSConfig.h` para ajustar as configurações SMP e a afinidade dos núcleos.
- Após as alterações, compile com `./build.sh` e grave com `./flasher.sh`.

## Solução de problemas

- **Submódulos:** execute `git submodule update --init --recursive`.
- **Ninja informa que `CMakeFiles/rules.ninja` está ausente:** o diretório de compilação pode estar com uma configuração CMake incompleta ou antiga. Execute `./build.sh` para removê-lo e configurar uma compilação limpa. Isso também apaga todos os arquivos existentes em `build/`.
- **CMake não consegue baixar o picotool:** instale o `picotool` ou, se não precisar do arquivo UF2, configure com `-DPICO_NO_PICOTOOL=1`. Essa opção desabilita a geração do UF2.
- **OpenOCD:** confirme que a instalação possui suporte ao RP2350 e localiza `rp2350.cfg`.
- **Gravação SWD:** verifique alimentação, GND comum, SWCLK, SWDIO e permissões USB da PicoProbe.
- **Serial sem saída:** confira a porta CDC da PicoProbe, as conexões UART, o GND e a configuração 250000/8N1.
- **Mensagens iniciais ausentes:** abra o monitor serial antes de reiniciar a placa.


## Referências

- [Documentação Raspberry Pi Debug Probe](https://www.raspberrypi.com/documentation/microcontrollers/debug-probe.html)
- [Releases do firmware Debug Probe](https://github.com/raspberrypi/debugprobe/releases)
- [Raspberry Pi Pico SDK](https://github.com/raspberrypi/pico-sdk)
- [FreeRTOS Kernel](https://github.com/FreeRTOS/FreeRTOS-Kernel)
- [OpenOCD da Raspberry Pi](https://github.com/raspberrypi/openocd)
- [Case para PicoProbe](https://www.thingiverse.com/thing:5566804)

## Licença

Os arquivos originais deste projeto estão licenciados sob a [Licença MIT](LICENSE). Pico SDK, FreeRTOS e o case de terceiros mantêm suas respectivas licenças.
