# DX12 Soğuk Açılışta Siyah Tahta Araştırması ve Tek Ayarlı Düzeltme

## 1. Test Ortamı

- **Motor:** Unreal Engine `5.6.1` (`CL 44394996`, `MSVC 14.38.33130`, `Windows SDK 10.0.26100.0`)
- **OS:** Windows 11 `26H2` (`10.0.26300.10251`)
- **CPU / iGPU:** AMD Ryzen AI 7 350 / AMD Radeon 860M (`Adrenalin 26.12.1`, `32.0.32031.5009`, `12-13-2026`)
- **GPU:** `NVIDIA GeForce RTX 5060 Laptop GPU` (Sürücü: **`621.47`** / `32.0.16.2147`, Tarih: `11-28-2026`)
- **RHI / Shader platformu:** `D3D12 SM5` vs `D3D11 SM5` (`PCD3D_SM5`)

## 2. Kök Neden (UE `5.6.1` Kaynak Kodu ile Doğrulandı)

`Engine/Source/Runtime/Engine/Private/PSOPrecache.cpp:40-55`:

```cpp
int32 GPSOProxyCreationWhenPSOReady = 1; // varsayılan: 1 (ECVF_ReadOnly)
int32 GPSOProxyCreationDelayStrategy = 0; // varsayılan: 0 ("delay creation until PSOs are ready")
```

- **DX11** üzerinde asenkron PSO ön-derleme geciktirmesi çalışmadığından tahta ilk soğuk açılıştan itibaren **`121/121`** görünür.
- **DX12** üzerinde sürücü PSO önbelleği (`DXCache` / `D3DSCache`) soğukken (`r.D3D12.PSO.DiskCache=0`, paketlenmiş `CityGames_PCD3D_SM5.stable.upipelinecache` yok), log'da `LogD3D12RHI: Waited for PSO creation for 100–200ms` görülür ve `r.PSOPrecache.ProxyCreationWhenPSOReady=1` + `DelayStrategy=0` nedeniyle `StaticMeshComponent` / `InstancedStaticMeshComponent` render proxy'leri (`FPrimitiveSceneProxy`) geciktirilir.
- Sonuç olarak yalnızca HUD ve unlit `UTextRenderComponent` etiketleri (`0 START`, `10`, `20`, `30`, `P1–P5`) çizilir; 3D tahta ve piyonlar **`0/121`** siyah görünür (`47 KB` PNG).
- Sürücü önbelleği ısındıktan sonra (`v0.2-lan-test-1ebef54` için 3. DX12 açılışından itibaren) aynı değişmemiş `.exe` ile **`CityGames\Saved` silinse bile** tüm DX12 açılışları **`121/121`** dönmeye başlar.

## 3. Tek Ayarlı İzolasyon Matrisi (`v0.2-lan-test-1ebef54`, değişmemiş `.exe`)

| Aşama / Tek ayar | Renderer | Sonuç | Not |
| --- | --- | --- | --- |
| İlk soğuk `TestWin64Graphics.ps1 -Runs 2` | DX11 (Run 1 & 2) | `121/121`, `121/121` | Temiz |
| İlk soğuk `TestWin64Graphics.ps1 -Runs 2` | DX12 (Run 1 & 2) | `0/121`, `0/121` | `dx12-1.log`: `Waited for PSO creation for 100–200ms`; `dx12-1.png` (`47 KB`) |
| `baseline_dx12` (ısınmış sürücü önbelleği) | DX12 | `121/121` | `dx12-2.log` ile birebir aynı (zaman/yol hariç) |
| `-dpcvars=r.Shadow.Virtual.Enable=0` | DX12 | `121/121` | Isınmış önbellek |
| `-dpcvars=r.DynamicGlobalIlluminationMethod=0` | DX12 | `121/121` | Isınmış önbellek |
| `-dpcvars=r.ReflectionMethod=0` | DX12 | `121/121` | Isınmış önbellek |
| `-dpcvars=r.AntiAliasingMethod=0` | DX12 | `121/121` | Isınmış önbellek |
| `-dpcvars=r.Nanite=0` | DX12 | `121/121` | Isınmış önbellek |
| `-dpcvars=r.PSOPrecache.GlobalShaders=0` | DX12 | `121/121` | Isınmış önbellek |
| `-dpcvars=r.D3D12.Bindless.ResourceDescriptorHeapSize=0` | DX12 | `121/121` | Isınmış önbellek |
| `-ExecCmds=viewmode unlit` | DX12 | `121/121` | Isınmış önbellek |
| `-dpcvars=r.MeshDrawCommands.UseCachedCommands=0` | DX12 | `121/121` | Isınmış önbellek |
| `-sm6` / `-d3ddebug` | DX12 | `EXIT=3` | Pakette yalnızca `PCD3D_SM5` pişirildi / debug layer yok |
| `repro_1..4` (ardışık 4 açılış) | DX12 | `121/121` (4/4) | Tutarlı |
| `CityGames\Saved` silinmiş (`COLD_SAVED_DX12`) | DX12 | `121/121` | Önbelleğin proje `Saved` dışında sürücüde (`DXCache`/`D3DSCache`) olduğunu doğruladı |
| Tekrar `TestWin64Graphics.ps1 -Runs 2` | DX11 & DX12 | `4/4 121/121` | DX11 ve DX12 tam temiz |

## 4. Uygulanan Tek Ayarlı Düzeltme ve Doğrulama

`Config/DefaultEngine.ini` içine **yalnızca tek satır** eklendi:

```ini
[ConsoleVariables]
r.PSOPrecache.ProxyCreationWhenPSOReady=0
```

Bu ayar, DX12'de PSO derlemesi henüz tamamlanmamış olsa bile render proxy'lerin ilk kareden itibaren oluşturulmasını sağlar.

### Yeni Paket (`CityGames-Win64-DX12Fix`) Doğrulama Sonuçları
- **`CityGamesEditor` (UE `5.6.1`, `MSVC 14.38.33130`):** `Result: Succeeded` (`55.10 sn`, 0 hata, 0 uyarı)
- **`Automation RunTests CityGames.`:** **`8/8 Result={Success}` (`EXIT CODE: 0`)**
- **`RunUAT.bat BuildCookRun` (Win64 Development):** `BUILD SUCCESSFUL` (`ExitCode=0`, `55.93 sn`)
- **`dx12-1.log` doğrulaması:** `LogConfig: Set CVar [[r.PSOPrecache.ProxyCreationWhenPSOReady:0]]` uygulandı ve soğuk `Waited for PSO creation for 100ms` (kare 1–2) oluşmasına rağmen tahta çizildi.
- **`TestWin64Graphics.ps1 -Runs 2`:**
  | Run | Renderer | Visible / Total | Passed |
  | --- | --- | --- | --- |
  | 1 | **DX11** | **`121 / 121`** | **True** |
  | 1 | **DX12** | **`121 / 121`** | **True** |
  | 2 | **DX11** | **`121 / 121`** | **True** |
  | 2 | **DX12** | **`121 / 121`** | **True** |
  *(Her iki `dx11-1.png` ve `dx12-1.png` görsel olarak incelendi: 40 kare, 5 piyon `P1–P5` ve HUD tam görünür.)*
- **`TestLanLoopback.ps1`:** **`Local CU10 passed. Three turns matched, P0 owns tile 3, balances are 652 and 488.`** (`EXIT=0`)
- Mevcut `v0.1-lan-test` ve `v0.2-lan-test-1ebef54` GitHub Release paketleri değiştirilmeden korundu.
