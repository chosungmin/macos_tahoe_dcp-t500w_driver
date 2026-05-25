# Brother DCP-T500W — macOS Driver

> **언어 / Language**
> [한국어](#한국어) · [English](#english)

---

<a name="한국어"></a>

# 한국어

Brother 공식 드라이버가 설치되지 않는 macOS 버전(12 Monterey ~ 26 이상)에서  
**DCP-T500W를 Wi-Fi 또는 USB로 사용할 수 있게 해주는 CUPS 기반 커스텀 드라이버**입니다.

## 목차

- [작동 원리](#작동-원리)
- [요구 사항](#요구-사항)
- [설치](#설치)
- [사용법](#사용법)
- [지원 용지 및 옵션](#지원-용지-및-옵션)
- [제거](#제거)
- [파일 구조](#파일-구조)
- [문제 해결](#문제-해결)
- [잉크 잔량 확인](#잉크-잔량-확인)
- [라이선스](#라이선스)

---

## 작동 원리

```
앱 (PDF 출력)
    │
    ▼
CUPS (cgpdftoraster)       ← macOS 내장
    │
    ▼
rastertopwg                ← macOS 내장 CUPS 필터
    │  PWG Raster 1.0
    ▼
Brother DCP-T500W          ← 프린터 네이티브 지원 포맷
  (ipp://[IP]/ipp/print)
```

공식 드라이버의 독점 바이너리(`rastertobrotherT300.bundle`) 없이,  
프린터가 기본 지원하는 **IPP + PWG Raster** 프로토콜로 직접 통신합니다.

---

## 요구 사항

| 항목 | 내용 |
|------|------|
| OS | macOS 12 Monterey 이상 (macOS 26 포함) |
| CUPS | 2.x (macOS 기본 탑재) |
| 연결 | Wi-Fi (동일 네트워크) 또는 USB |
| 권한 | sudo |

---

## 설치

### 1. 저장소 클론

```bash
git clone <이 저장소 URL>
cd brother_dcp-t500w
```

### 2. 설치 스크립트 실행

**자동 탐색 (권장)** — 네트워크에서 DCP-T500W를 자동으로 찾아 등록합니다.

```bash
sudo bash scripts/install.sh
```

**IP 직접 지정** — 프린터 IP를 이미 알고 있는 경우.

```bash
sudo bash scripts/install.sh {ip_address}
```

**USB 연결** — USB 케이블로 연결된 경우.

```bash
sudo bash scripts/install.sh usb
```

### 3. 설치 확인

```bash
lpstat -p BrotherDCPT500W   # 프린터 상태 확인
lpstat -d                    # 기본 프린터 확인
```

정상 설치 시 출력 예시:
```
BrotherDCPT500W 프린터가 대기 중입니다.
시스템 기본 대상: BrotherDCPT500W
```

---

## 사용법

### 테스트 페이지 인쇄

```bash
lp -d BrotherDCPT500W /usr/share/cups/data/testprint
```

### PDF 파일 인쇄

```bash
lp -d BrotherDCPT500W 파일.pdf
```

### 옵션 지정 인쇄

```bash
# 흑백으로 인쇄
lp -d BrotherDCPT500W -o ColorModel=Gray 파일.pdf

# A4 용지, 고품질
lp -d BrotherDCPT500W -o media=A4 -o cupsPrintQuality=High 파일.pdf

# 광택 사진 용지, 4x6
lp -d BrotherDCPT500W -o media=4x6 -o MediaType=PhotographicGlossy 사진.jpg

# 여러 장 복사
lp -d BrotherDCPT500W -n 3 파일.pdf
```

### 인쇄 대기열 확인 / 취소

```bash
lpq -P BrotherDCPT500W           # 현재 대기열 보기
lprm -P BrotherDCPT500W <작업ID>  # 특정 작업 취소
lprm -P BrotherDCPT500W -         # 전체 대기열 취소
```

### macOS 인쇄 대화상자에서 사용

시스템 환경설정 → 프린터 및 스캐너에서 **BrotherDCPT500W**가 표시되면  
모든 앱(Pages, Preview, Safari 등)의 인쇄(⌘P) 메뉴에서 바로 선택할 수 있습니다.

---

## 지원 용지 및 옵션

### 용지 크기 (`-o media=`)

| 옵션 값 | 크기 |
|---------|------|
| `A4` | A4 210×297mm |
| `Letter` | Letter 8.5×11인치 |
| `Legal` | Legal 8.5×14인치 |
| `B5` | B5 JIS 182×257mm |
| `A5` | A5 148×210mm |
| `A6` | A6 105×148mm |
| `4x6` | 사진 4×6인치 |
| `5x7` | 사진 5×7인치 |
| `3.5x5` | L판 사진 89×127mm |
| `Env10` | 봉투 #10 |
| `EnvDL` | 봉투 DL |

### 용지 종류 (`-o MediaType=`)

| 옵션 값 | 설명 |
|---------|------|
| `Stationery` | 일반 용지 (기본값) |
| `StationeryInkjet` | 잉크젯 전용지 |
| `PhotographicGlossy` | 광택 사진 용지 |

### 색상 모드 (`-o ColorModel=`)

| 옵션 값 | 설명 |
|---------|------|
| `RGB` | 컬러 (기본값) |
| `Gray` | 흑백 |

### 인쇄 품질 (`-o cupsPrintQuality=`)

| 옵션 값 | 설명 |
|---------|------|
| `Normal` | 일반 품질 (기본값) |
| `High` | 고품질 |

---

## 제거

```bash
sudo bash scripts/uninstall.sh
```

---

## 파일 구조

```
brother_dcp-t500w/
├── ppd/
│   └── Brother-DCP-T500W.ppd     # CUPS 프린터 기능 명세 (PPD)
├── scripts/
│   ├── install.sh                 # 설치 스크립트
│   └── uninstall.sh               # 제거 스크립트
├── src/
│   └── rastertobrotherink.c       # USB 연결용 커스텀 CUPS 필터 (fallback)
└── README.md
```

---

## 문제 해결

### 프린터를 찾을 수 없음

```bash
# 프린터 IP 직접 확인 (프린터 액정 메뉴 → 네트워크 → IP 주소)
sudo bash scripts/install.sh <프린터IP>
```

### 인쇄 작업이 멈춤 / 응답 없음

```bash
# CUPS 로그 확인
sudo tail -30 /var/log/cups/error_log

# 프린터 재연결
sudo lpadmin -x BrotherDCPT500W
sudo bash scripts/install.sh
```

### macOS 재부팅 후 프린터가 사라짐

프린터 IP가 DHCP로 변경됐을 수 있습니다.

```bash
# 현재 프린터 IP 확인 후 재설치
sudo bash scripts/install.sh <새IP>
```

> **팁**: 공유기에서 DCP-T500W의 MAC 주소(`64:4B:F0:xx:xx:xx`)로 고정 IP를 설정해두면  
> 재발을 방지할 수 있습니다.

### "프린터가 응답하지 않음" 오류

```bash
# 프린터 IPP 통신 테스트
ipptool -tv "ipp://{ip_address}/ipp/print" get-printer-attributes.test
```

정상 응답이면 `successful-ok`가 출력됩니다.

---

## 잉크 잔량 확인

```bash
ipptool -tv "ipp://{ip_address}/ipp/print" get-printer-attributes.test \
    | grep "marker"
```

> DCP-T500W는 잉크 잔량을 정확한 수치 대신 프린터 액정 디스플레이로 표시합니다.  
> IPP 응답의 `-2` 값은 "미보고(unknown)"를 의미하며 정상입니다.

---

## 라이선스

MIT

---
---

<a name="english"></a>

# English

A CUPS-based custom driver that enables the Brother DCP-T500W to work on macOS versions  
(12 Monterey through 26 and beyond) where the official Brother driver fails to install.

## Table of Contents

- [How It Works](#how-it-works)
- [Requirements](#requirements)
- [Installation](#installation)
- [Usage](#usage)
- [Supported Media & Options](#supported-media--options)
- [Uninstall](#uninstall)
- [File Structure](#file-structure)
- [Troubleshooting](#troubleshooting)
- [Checking Ink Levels](#checking-ink-levels)
- [License](#license)

---

## How It Works

```
App (Print to PDF)
    │
    ▼
CUPS (cgpdftoraster)       ← built into macOS
    │
    ▼
rastertopwg                ← built-in CUPS filter
    │  PWG Raster 1.0
    ▼
Brother DCP-T500W          ← natively supported format
  (ipp://[IP]/ipp/print)
```

Rather than relying on Brother's proprietary binary (`rastertobrotherT300.bundle`),  
this driver communicates directly over **IPP + PWG Raster** — a protocol the printer supports natively.

---

## Requirements

| Item | Details |
|------|---------|
| OS | macOS 12 Monterey or later (including macOS 26) |
| CUPS | 2.x (pre-installed on macOS) |
| Connection | Wi-Fi (same network) or USB |
| Permissions | sudo |

---

## Installation

### 1. Clone the repository

```bash
git clone <repository URL>
cd brother_dcp-t500w
```

### 2. Run the install script

**Auto-discover (recommended)** — Finds the DCP-T500W on your network automatically.

```bash
sudo bash scripts/install.sh
```

**Specify IP directly** — Use this if you already know the printer's IP address.

```bash
sudo bash scripts/install.sh {ip_address}
```

**USB connection** — Use this if the printer is connected via USB cable.

```bash
sudo bash scripts/install.sh usb
```

### 3. Verify the installation

```bash
lpstat -p BrotherDCPT500W   # Check printer status
lpstat -d                    # Check default printer
```

Expected output on success:
```
printer BrotherDCPT500W is idle.
system default destination: BrotherDCPT500W
```

---

## Usage

### Print a test page

```bash
lp -d BrotherDCPT500W /usr/share/cups/data/testprint
```

### Print a PDF file

```bash
lp -d BrotherDCPT500W file.pdf
```

### Print with options

```bash
# Print in black & white
lp -d BrotherDCPT500W -o ColorModel=Gray file.pdf

# A4 paper, high quality
lp -d BrotherDCPT500W -o media=A4 -o cupsPrintQuality=High file.pdf

# Glossy photo paper, 4x6
lp -d BrotherDCPT500W -o media=4x6 -o MediaType=PhotographicGlossy photo.jpg

# Multiple copies
lp -d BrotherDCPT500W -n 3 file.pdf
```

### Manage the print queue

```bash
lpq -P BrotherDCPT500W           # View current queue
lprm -P BrotherDCPT500W <job-id>  # Cancel a specific job
lprm -P BrotherDCPT500W -         # Cancel all jobs
```

### Printing from macOS apps

Once installed, **BrotherDCPT500W** appears in System Settings → Printers & Scanners  
and is available in the Print dialog (⌘P) of any app (Pages, Preview, Safari, etc.).

---

## Supported Media & Options

### Paper Size (`-o media=`)

| Value | Size |
|-------|------|
| `A4` | A4 210×297mm |
| `Letter` | Letter 8.5×11in |
| `Legal` | Legal 8.5×14in |
| `B5` | B5 JIS 182×257mm |
| `A5` | A5 148×210mm |
| `A6` | A6 105×148mm |
| `4x6` | Photo 4×6in |
| `5x7` | Photo 5×7in |
| `3.5x5` | L-size Photo 89×127mm |
| `Env10` | Envelope #10 |
| `EnvDL` | Envelope DL |

### Media Type (`-o MediaType=`)

| Value | Description |
|-------|-------------|
| `Stationery` | Plain paper (default) |
| `StationeryInkjet` | Inkjet paper |
| `PhotographicGlossy` | Glossy photo paper |

### Color Mode (`-o ColorModel=`)

| Value | Description |
|-------|-------------|
| `RGB` | Color (default) |
| `Gray` | Black & white |

### Print Quality (`-o cupsPrintQuality=`)

| Value | Description |
|-------|-------------|
| `Normal` | Standard quality (default) |
| `High` | High quality |

---

## Uninstall

```bash
sudo bash scripts/uninstall.sh
```

---

## File Structure

```
brother_dcp-t500w/
├── ppd/
│   └── Brother-DCP-T500W.ppd     # CUPS printer description (PPD)
├── scripts/
│   ├── install.sh                 # Installation script
│   └── uninstall.sh               # Uninstall script
├── src/
│   └── rastertobrotherink.c       # Custom CUPS filter for USB (fallback)
└── README.md
```

---

## Troubleshooting

### Printer not found

```bash
# Check the printer's IP on its LCD menu: Network → IP Address
sudo bash scripts/install.sh <printer-ip>
```

### Print job stalls / no response

```bash
# Check CUPS error log
sudo tail -30 /var/log/cups/error_log

# Re-register the printer
sudo lpadmin -x BrotherDCPT500W
sudo bash scripts/install.sh
```

### Printer disappears after reboot

The printer's IP may have changed via DHCP.

```bash
# Re-install with the new IP
sudo bash scripts/install.sh <new-ip>
```

> **Tip**: Assign a static IP to the DCP-T500W in your router using its  
> MAC address (`64:4B:F0:xx:xx:xx`) to prevent this from recurring.

### "Printer not responding" error

```bash
# Test IPP connectivity
ipptool -tv "ipp://{ip_address}/ipp/print" get-printer-attributes.test
```

A healthy response ends with `successful-ok`.

---

## Checking Ink Levels

```bash
ipptool -tv "ipp://{ip_address}/ipp/print" get-printer-attributes.test \
    | grep "marker"
```

> The DCP-T500W does not report precise ink levels over IPP.  
> A value of `-2` in the response means "unknown" — this is normal.  
> Check actual ink levels on the printer's LCD display.

---

## License

MIT
