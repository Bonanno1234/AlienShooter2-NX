# Alien Shooter 2: Reloaded — Nintendo Switch Port (`AlienShooter2-NX`)

<img width="1280" height="720" alt="2030042920075500" src="https://github.com/user-attachments/assets/8d141a28-65a7-4b50-8f8b-8aaea4185364" />

**English** | [Tiếng Việt](#tiếng-việt)

Native ARM64 static recompilation port of **Alien Shooter 2: Reloaded** (2009, Sigma Team) for **Nintendo Switch** (Atmosphere / libnx / EGL / OpenGL ES / `audout`).

**Port By Bonano** — Version **1.0.0 Final**

> **Legal Notice:** This repository contains **no copyrighted game files, binaries, scripts, or assets** from *Alien Shooter 2: Reloaded*. You must provide your own legally owned copy of the game (Steam / DRM-free PC version).

---

## Features

- **Native ARM64 Static Recompilation**: Full x86-to-C static recompilation via `pcrecomp` compiled with `devkitA64` (`-march=armv8-a+crc+crypto -mtune=cortex-a57`).
- **Hardware-Accelerated OpenGL ES Renderer**: Custom D3D9-to-GLES translation layer tuned for Switch NV120 (Mesa 20.1 / nouveau):
  - **16:9 Fullscreen scaling** (`800×600` internal backbuffer scaled cleanly to `1280×720`).
  - **TinyTexCache** (96 pre-warmed `64×16` `RGBA8` texture slots) eliminating micro-stutters on dialogue popups, notifications, and HUD text while keeping all in-game text crisp and corruption-free.
  - **Synchronized Offscreen-to-Backbuffer Depth Clear** fixing the classic splash/title logo center-cut Z occlusion bug while preserving proper lightmap rendering.
  - **Optimized Defaults**: Shadows OFF / Details Medium for smooth combat performance.
- **Smart Dynamic Clock Scaling (`clkrst`)**:
  - **FastLoad profile** (`1785 MHz CPU / 307 MHz GPU`) during startup loading.
  - **Balanced Gameplay profile** (`1581 MHz CPU / 384 MHz GPU`) delivering **59–60 FPS** in menus and **40–47 FPS** in active combat while staying cool and battery-friendly.
  - Cleanly restores stock Switch clocks (`1020 MHz / 307 MHz`) on exit (with `apm` fallback).
- **Native Switch Controls & Audio**:
  - Smooth **Twin-Stick** aiming & movement + Handheld **Touchscreen** support.
  - Native Switch `audout` (48 kHz) audio + `swkbd` on-screen keyboard for profile names and manual cheats.
  - Built-in **`L + R` Cheat Hotkeys** for quick access during gameplay.

---
<img width="1280" height="720" alt="2030042920080300" src="https://github.com/user-attachments/assets/bbdb13ff-94f1-48b9-876e-9918b95c06e2" />

## Installation (Nintendo Switch)

1. Download **`AlienShooter2_Switch_v1.0.0.zip`** from the [Releases](../../releases) page.
2. Extract the `switch/` folder to the root of your Switch SD card:
   ```text
   sdmc:/switch/alienshooter2/AlienShooter2.nro
   sdmc:/switch/alienshooter2/fonts/DejaVuSansCondensed-Bold.ttf
   sdmc:/switch/alienshooter2/fonts/DejaVuSansMono-Bold.ttf
   ```
3. Copy your own PC installation of **Alien Shooter 2: Reloaded** into:
   ```text
   sdmc:/switch/alienshooter2/gamedata/
   ```
   Ensure `sdmc:/switch/alienshooter2/gamedata/AlienShooter.exe` and the game folders (`Maps/`, `Vid/`, `Wav/`, `Music/`, `Sounds/`, `Save/`, etc.) are present inside `gamedata/`.
4. Launch the Homebrew Menu in **Full RAM mode (Title Override)** — hold **R** while opening any installed title — and run **Alien Shooter 2: Reloaded**.

> **Saves & Logs:**
> - Save files: `sdmc:/switch/alienshooter2/saves/`
> - Runtime log: `sdmc:/switch/alienshooter2/log.txt`

---

## Controls

| Input | Action |
|---|---|
| **Left Stick / D-Pad** | Move (`WASD`) |
| **Right Stick** | Aim / Cursor (Twin-Stick) |
| **ZR** | Fire / Left Click |
| **ZL** | Move to cursor / Right Click |
| **L / R** | Switch Weapon (Mouse Wheel) |
| **A** | Action / Confirm (`Space`) |
| **B** | Confirm (`Enter`) |
| **X** | Reload (`R`) |
| **Y** | Inventory (`I`) |
| **L3** (Click Left Stick) | Flashlight (`F`) |
| **R3** (Click Right Stick) | Open Switch Keyboard (`swkbd`) |
| **Plus (+)** | Menu / Back (`Esc`) |
| **Minus (-)** | Info / Map (`Tab`) |
| **Plus + Minus** (Hold) | Exit to Homebrew Menu |
| **Touchscreen** (Handheld) | Direct touch input |

### Built-in Cheat Hotkeys (`L + R + Button`)

Hold **L + R** simultaneously, then press:

| Combo | Effect | Cheat Code |
|---|---|---|
| `L + R + D-Pad Up` | God Mode / Invincibility | `st2` |
| `L + R + D-Pad Down` | +15,000 Health | `st1` |
| `L + R + D-Pad Left` | Refill All Ammo | `stammo` |
| `L + R + D-Pad Right` | +100,000 Money | `stm` |
| `L + R + A` | Max Skills (100→200) + 50,000 Money | `stgod` |
| `L + R + X` | Kill All Enemies on Map | `stk9` |
| `L + R + Y` | Open Shop Anywhere | `stshop` |
| `L + R + B` | Level Up (+EXP) | `stexp` |
| `L + R + Plus (+)` | Instant Win Level (Campaign) | `stwnn` |
| `L + R + Minus (-)` | +50 Movement Speed | `cheats` |

---

## Building from Source

### Prerequisites
- [devkitPro](https://devkitpro.org/) with `devkitA64`, `libnx`, `switch-mesa`, `switch-libdrm_nouveau`, and `switch-tools` (`elf2nro`, `nacptool`).
- [pcrecomp](https://github.com/sp00nznet/pcrecomp) (for lifting your own `AlienShooter.exe` into `gen/recomp_*.c`).
- Windows PowerShell (or adapt the compiler flags in `switch_port/build_*.ps1` for Linux/macOS).

### Build Steps
1. Place your legally owned `AlienShooter.exe` in the repository root and generate the lifted C sources into `gen/` using `scripts/run_lift.py` + `pcrecomp`.
2. Compile the lifted guest object files:
   ```powershell
   $env:DEVKITPRO = 'C:/devkitPro'
   powershell -ExecutionPolicy Bypass -File .\switch_port\build_guest_switch.ps1
   ```
3. Compile the Switch host, D3D9-GLES runtime, MojoShader, and link `AlienShooter2.nro`:
   ```powershell
   $env:DEVKITPRO = 'C:/devkitPro'
   powershell -ExecutionPolicy Bypass -File .\switch_port\build_host_switch.ps1
   ```
   The compiled NRO is output to `switch_build/SD_CARD/switch/alienshooter2/AlienShooter2.nro`.

<img width="1280" height="720" alt="2030042920083400" src="https://github.com/user-attachments/assets/a41b375e-20e8-4d6b-8645-5d758378758c" />

---


## Tiếng Việt

Bản port **ARM64 native (static recompilation)** của **Alien Shooter 2: Reloaded** (2009, Sigma Team) cho **Nintendo Switch** (Atmosphere / libnx / EGL / OpenGL ES / `audout`).

**Port By Bonano** — Phiên bản **1.0.0 Final**

> **Lưu ý bản quyền:** Kho mã nguồn này **không chứa bất kỳ file game, mã nhị phân, script hay tài nguyên có bản quyền nào** của *Alien Shooter 2: Reloaded*. Bạn cần tự cung cấp bản game PC hợp pháp (Steam / DRM-free).

### Tính năng nổi bật
- **Biên dịch tĩnh ARM64 native**: Dịch ngược x86-to-C qua `pcrecomp` và biên dịch bằng `devkitA64`.
- **Renderer OpenGL ES tăng tốc phần cứng** tối ưu riêng cho Switch NV120 (Mesa 20.1 / nouveau):
  - **Toàn màn hình 16:9** (`800×600` scale mượt lên `1280×720`).
  - **TinyTexCache** (96 khe texture `64×16` `RGBA8` nạp sẵn) hết hẳn khựng lag khi hiện thông báo điện thoại, hộp thoại và HUD — chữ trong game sắc nét, không lỗi font.
  - **Đồng bộ xóa Depth/Stencil giữa offscreen RT và backbuffer**: Sửa dứt điểm lỗi logo bị mất khoảng đen ở giữa mà vẫn giữ nguyên lightmap chuẩn.
  - **Thiết lập tối ưu sẵn**: Shadow OFF / Details Medium giúp combat mượt mà.
- **Tối ưu xung nhịp thông minh (`clkrst`)**:
  - **FastLoad** (`1785 MHz CPU / 307 MHz GPU`) lúc nạp game.
  - **Gameplay cân bằng** (`1581 MHz CPU / 384 MHz GPU`) đạt **59–60 FPS** ở menu và **40–47 FPS** trong trận chiến, mát máy và tiết kiệm pin.
  - Tự động trả về xung mặc định (`1020 MHz / 307 MHz`) khi thoát game.
- **Điều khiển & âm thanh chuẩn Switch**:
  - Twin-Stick mượt mà, hỗ trợ cảm ứng Handheld, âm thanh `audout` 48 kHz, bàn phím ảo `swkbd` và bộ **phím tắt Cheat `L + R`** tích hợp sẵn.
  
<img width="1280" height="720" alt="2030042920073600" src="https://github.com/user-attachments/assets/2fea6385-e823-4a5e-9482-98cead5f0de8" />

### Hướng dẫn cài đặt trên Nintendo Switch

1. Tải **`AlienShooter2_Switch_v1.0.0.zip`** ở mục [Releases](../../releases).
2. Giải nén thư mục `switch/` vào gốc thẻ nhớ SD Switch:
   ```text
   sdmc:/switch/alienshooter2/AlienShooter2.nro
   sdmc:/switch/alienshooter2/fonts/DejaVuSansCondensed-Bold.ttf
   sdmc:/switch/alienshooter2/fonts/DejaVuSansMono-Bold.ttf
   ```
3. Chép toàn bộ dữ liệu game PC **Alien Shooter 2: Reloaded** của bạn (gồm `AlienShooter.exe` và các thư mục `Maps/`, `Vid/`, `Wav/`, `Music/`, `Sounds/`, `Save/`...) vào:
   ```text
   sdmc:/switch/alienshooter2/gamedata/
   ```
4. Mở Homebrew Menu ở chế độ **Full RAM (Title Override)** — giữ nút **R** khi mở một game bất kỳ — rồi chạy **Alien Shooter 2: Reloaded**.

> **Save & Log:**
> - Save game: `sdmc:/switch/alienshooter2/saves/`
> - File log: `sdmc:/switch/alienshooter2/log.txt`

### Sơ đồ điều khiển
- **Cần trái / D-Pad**: Di chuyển (`WASD`) | **Cần phải**: Ngắm bắn / Di chuột (Twin-Stick)
- **ZR**: Bắn / Click trái | **ZL**: Di chuyển tới điểm / Click phải | **L / R**: Đổi vũ khí
- **A / B / X / Y**: Space / Enter / Nạp đạn (`R`) / Kho đồ (`I`)
- **L3**: Đèn pin (`F`) | **R3**: Mở bàn phím ảo Switch (`swkbd`)
- **Plus (+)**: Menu (`Esc`) | **Minus (-)**: Bảng thông tin (`Tab`) | **Giữ + và -**: Thoát game
- **Cảm ứng (Handheld)**: Chạm trực tiếp trên màn hình

### Phím tắt Cheat (`Giữ L + R + Nút`)
- `D-Pad Lên`: Bất tử (`st2`) | `D-Pad Xuống`: +15.000 Máu (`st1`)
- `D-Pad Trái`: Đầy đạn (`stammo`) | `D-Pad Phải`: +100.000 Tiền (`stm`)
- `A`: Max kỹ năng + 50.000 Tiền (`stgod`) | `X`: Diệt sạch quái trên map (`stk9`)
- `Y`: Mở cửa hàng mọi lúc (`stshop`) | `B`: Lên cấp / +EXP (`stexp`)
- `Plus (+)`: Thắng màn ngay (`stwnn`) | `Minus (-)`: +50 Tốc độ (`cheats`)

---

## Credits & Acknowledgments

<img width="1280" height="720" alt="2030042920054200" src="https://github.com/user-attachments/assets/35b3dff8-38ae-48b6-9b17-1725ad6db2d3" />

- **Port By Bonano** — Native Nintendo Switch host, EGL/GLES2 integration, `clkrst` clock profiles, `TinyTexCache`, depth-clear sync fix, `audout` audio, Twin-Stick controls, touchscreen, `swkbd`, and cheat hotkeys.
- **badcats72** — [`alienshooter2-portmaster`](https://github.com/badcats72/alienshooter2-portmaster) runtime foundation.
- **manuelpllull** — [`nfsu2-recompiled-r36s`](https://github.com/manuelpllull/nfsu2-recompiled-r36s) D3D9-GLES & guest runtime architecture.
- **sp00nznet** — [`pcrecomp`](https://github.com/sp00nznet/pcrecomp) x86 static recompiler.
- **Ryan C. Gordon (icculus)** — MojoShader (zlib License).
- **Xiph.org Foundation** — libvorbis math/lookup routines (BSD License).
- **Sean Barrett** — `stb_truetype` (Public Domain / MIT).
- **DejaVu Fonts** — Open-source UI font fallback.

See [NOTICE.md](NOTICE.md) and [LICENSE](LICENSE) for full licensing details.
