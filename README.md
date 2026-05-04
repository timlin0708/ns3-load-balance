# NS-3 Load Balancing Project

## Project Goal
Simulate UE mobility and base station load balancing in NS-3.

## Structure
- `ns3-src/`: NS-3 simulation source files
- `python/`: visualization and analysis scripts
- `config/`: scenario and parameter settings
- `output/`: simulation outputs
- `logs/`: runtime logs

## Workflow
1. Copy source file from `ns3-src/` to NS-3 `scratch/`
2. Run simulation in NS-3
3. Output CSV files to `output/`
4. Use Python scripts to visualize UE movement and BS load

## Notes
Do not commit large output files unless needed.

# LTE Handover Simulation (ns-3)

## Overview

This project simulates LTE handover behavior using ns-3.
It allows configuration of:

* Base stations (eNB)
* User equipments (UE)
* Mobility patterns
* Transmission power
* Simulation area (via coordinate scaling)

---

## Parameters Configuration Guide

### 1. Base Station (eNB)

#### 1.1 Number of eNBs

Modify in:

```cpp
g_enbNodes.Create(n);
```

* `n`: number of base stations

---

#### 1.2 eNB Positions

Modify in `SetupBaseStations()`:

```cpp
positionAlloc->Add(Vector(x, y, z));
```

Example:

```cpp
positionAlloc->Add(Vector(100, 500, 0.0));
positionAlloc->Add(Vector(600, 500, 0.0));
```

* `x`: distance (affects handover)
* `y`: lateral position
* `z`: height (usually 0)

---

#### 1.3 Transmission Power (TxPower)

Modify in:

```cpp
enbDev->GetPhy()->SetAttribute("TxPower", DoubleValue(value));
```

Typical values:

* 30 dBm → 1 W (default)
* 40 dBm → 10 W
* 43~46 dBm → realistic macro cell

---

### 2. User Equipment (UE)

#### 2.1 Number of UEs

```cpp
uint32_t ueCount = N;
```

---

#### 2.2 Initial Position (Static)

In `SetupUeStaticMobility()`:

```cpp
positionAlloc->Add(Vector(x, y, z));
```

To distribute UEs:

```cpp
positionAlloc->Add(Vector(150 + i * 5, 500, 0));
```

---

#### 2.3 Mobility (Moving UE)

Currently used:

```cpp
SetupUeMoveRight(ueCount);
```

Key parameters:

```cpp
double startX = 150.0;
double speed = 10.0;
double duration = g_simulationTime;
```

* `startX`: starting position
* `speed`: movement speed (m/s)
* `duration`: simulation time

---

### 3. Simulation Area

⚠️ ns-3 does NOT have a fixed "map size"

The area is defined by:

* eNB positions
* UE movement range

---

#### 3.1 Increase Area Size

Option A: Increase eNB spacing

```cpp
Vector(100, 500, 0)
Vector(2000, 500, 0)
```

Option B: Increase UE movement distance

```cpp
speed ↑ or duration ↑
```

---

### 4. Handover Parameters

Configured in:

```cpp
lteHelper->SetHandoverAlgorithmAttribute("Hysteresis", DoubleValue(hysteresis));
lteHelper->SetHandoverAlgorithmAttribute("TimeToTrigger", TimeValue(...));
```

* `Hysteresis`: signal margin before handover (dB)
* `TimeToTrigger`: delay before triggering handover (ms)

---

### 5. Pathloss Model

Current:

```cpp
ns3::FriisSpectrumPropagationLossModel
```

Alternative:

```cpp
ns3::LogDistancePropagationLossModel
```

* Friis → ideal free space
* LogDistance → more realistic attenuation

---

## Practical Recommendations

### Frequent Handover Scenario

* TxPower: 25~30 dBm
* eNB distance: large
* UE speed: high

---

### Realistic Scenario

* TxPower: 43 dBm
* Pathloss: LogDistance
* Moderate UE speed

---

### No Handover Scenario

* TxPower: 45+ dBm
* eNB very close

---

## Notes

* TxPower must match number of eNBs
* Large power + Friis model may eliminate handover
* UE movement is critical for triggering handover

---

## Output Files

* UE trace:

```
ue_trace.csv
```

* Base station load:

```
bs_load.csv
```

---

## Summary

| Parameter    | Effect              |
| ------------ | ------------------- |
| eNB position | coverage & handover |
| TxPower      | signal strength     |
| UE speed     | handover frequency  |
| area size    | topology scale      |

---



## 參數設定說明

### 1. 基地台（eNB）

#### 1.1 基地台數量

修改位置：

```cpp
g_enbNodes.Create(n);
```

* `n`：基地台數量

---

#### 1.2 基地台位置

在 `SetupBaseStations()` 中：

```cpp
positionAlloc->Add(Vector(x, y, z));
```

範例：

```cpp
positionAlloc->Add(Vector(100, 500, 0.0));
positionAlloc->Add(Vector(600, 500, 0.0));
```

參數說明：

* `x`：水平距離（影響 handover 發生）
* `y`：橫向位置
* `z`：高度（通常為 0）

---

#### 1.3 發射功率（TxPower）

修改位置：

```cpp
enbDev->GetPhy()->SetAttribute("TxPower", DoubleValue(value));
```

常見設定：

* 30 dBm → 1W（預設）
* 40 dBm → 10W
* 43 ~ 46 dBm → 接近真實基地台

---

### 2. 使用者設備（UE）

#### 2.1 UE 數量

```cpp
uint32_t ueCount = N;
```

---

#### 2.2 初始位置（靜態）

在 `SetupUeStaticMobility()`：

```cpp
positionAlloc->Add(Vector(x, y, z));
```

分散 UE 範例：

```cpp
positionAlloc->Add(Vector(150 + i * 5, 500, 0));
```

---

#### 2.3 移動模型（動態 UE）

目前使用：

```cpp
SetupUeMoveRight(ueCount);
```

關鍵參數：

```cpp
double startX = 150.0;
double speed = 10.0;
double duration = g_simulationTime;
```

說明：

* `startX`：起始位置
* `speed`：移動速度（m/s）
* `duration`：模擬時間

---

### 3. 場景大小（重要概念）

⚠️ ns-3 沒有固定「地圖大小」參數
場景大小由以下決定：

* 基地台位置
* UE 移動範圍

---

#### 3.1 放大場景的方法

方法一：拉開基地台距離

```cpp
Vector(100, 500, 0)
Vector(2000, 500, 0)
```

方法二：增加 UE 移動距離

```cpp
speed ↑ 或 duration ↑
```

---

### 4. Handover 參數

設定位置：

```cpp
lteHelper->SetHandoverAlgorithmAttribute("Hysteresis", DoubleValue(hysteresis));
lteHelper->SetHandoverAlgorithmAttribute("TimeToTrigger", TimeValue(...));
```

參數說明：

* `Hysteresis`：訊號差門檻（dB）
* `TimeToTrigger`：觸發延遲（ms）

---

### 5. 路徑損耗模型（Pathloss）

目前使用：

```cpp
ns3::FriisSpectrumPropagationLossModel
```

可改為：

```cpp
ns3::LogDistancePropagationLossModel
```

差異：

* Friis → 理想自由空間
* LogDistance → 較接近真實環境

---

## 實驗建議設定

### 1. 頻繁 Handover（適合觀察切換）

* TxPower：25 ~ 30 dBm
* 基地台距離：較遠
* UE 速度：較快

---

### 2. 接近真實情境

* TxPower：43 dBm
* Pathloss：LogDistance
* UE 中等速度

---

### 3. 幾乎不發生 Handover

* TxPower：45 dBm 以上
* 基地台距離很近

---

## 注意事項

* TxPower 數量需與基地台數量一致
* 功率過高 + Friis 模型 → 幾乎不會 handover
* UE 移動是觸發 handover 的關鍵

---

## 輸出檔案

UE 軌跡：

```
ue_trace.csv
```

基地台負載：

```
bs_load.csv
```

---

## 總結

| 參數    | 影響            |
| ----- | ------------- |
| 基地台位置 | 覆蓋範圍、handover |
| 發射功率  | 訊號強度          |
| UE 速度 | handover 頻率   |
| 場景大小  | 網路拓樸          |

---
