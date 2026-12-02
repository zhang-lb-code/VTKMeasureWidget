# VTK 医学影像测量控件

本项目基于 VTK 9.0.3 与 Qt 5，提供三种可交互测量控件：

- 长度测量；
- 角度测量；
- HU 椭圆 ROI 测量。

三种控件都支持：

- 一个 widget 管理多个测量结果；
- 鼠标 / 触摸交互；
- hover 高亮；
- 点击选中；
- 删除选中 / 删除全部；
- 相机 pan / zoom / flip / rotate 后的显示同步；
- `SetEnabled(0)` 后保留测量结果但清除选中状态；
- 统一的深棕背景、黄色文字标签样式。

---

## 1. 目录结构

```text
CMakeLists.txt
main.cpp

vtkLengthMeasureWidget.h/.cpp
vtkLengthMeasureRepresentation.h/.cpp

vtkAngleMeasureWidget.h/.cpp
vtkAngleMeasureRepresentation.h/.cpp

vtkHUMeasureWidget.h/.cpp
vtkHUMeasureRepresentation.h/.cpp
```

`main.cpp` 是 Qt + `vtkImageViewer2` 的演示程序，工具栏可以切换：

```text
Normal Interaction
Length Measurement
Angle Measurement
HU Measurement
Delete Selected
```

---

## 2. 依赖

CMake 中要求的依赖：

```cmake
Qt5 5.12 Widgets
VTK 9.0
```

VTK 组件：

```text
CommonCore
CommonDataModel
FiltersGeneral
FiltersSources
ImagingSources
InteractionImage
InteractionStyle
InteractionWidgets
RenderingAnnotation
RenderingCore
RenderingOpenGL2
RenderingUI
GUISupportQt
```

其中：

- `RenderingAnnotation`：`vtkAxisActor2D` / `vtkLeaderActor2D`；
- `FiltersGeneral`：`vtkCursor2D`，用于触摸尺寸端点十字。

---

## 3. 编译

在项目目录执行：

```bash
cmake -S . -B build
cmake --build build --config Release
```

如果 CMake 找不到 Qt / VTK，需要手动指定：

```bash
cmake -S . -B build \
  -DQt5_DIR=<Qt5Config.cmake所在目录> \
  -DVTK_DIR=<VTKConfig.cmake所在目录>
```

Windows 下也可以用 Visual Studio Generator：

```powershell
cmake -S . -B build -G "Visual Studio 17 2022"
cmake --build build --config Release
```

生成目标：

```text
LengthMeasureDemo
```

---

## 4. 通用接入方式

所有 widget 都需要至少设置：

```cpp
measureWidget->SetInteractor(renderer->GetRenderWindow()->GetInteractor());
measureWidget->SetCurrentRenderer(renderer);
```

`SetCurrentRenderer()` 需要保留。不要依赖 VTK 根据鼠标位置自动查找 renderer，因为点击 Qt 工具栏按钮时鼠标不在渲染窗口中，可能导致 `FindPokedRenderer()` 返回空。

切换模式：

```cpp
measureWidget->SetEnabled(1);  // 启用测量
measureWidget->SetEnabled(0);  // 禁用测量
```

`On()` / `Off()` 与 `SetEnabled(1/0)` 等效，但推荐统一使用 `SetEnabled()`。

如果使用裸指针：

```cpp
widget = vtkLengthMeasureWidget::New();
...
widget->SetEnabled(0);
widget->Delete();
widget = nullptr;
```

widget 析构时会自动清理自己创建的 measurement props。

---

## 5. 长度测量

### 交互

按下左键确定起点，拖动确定终点，松开完成：

```text
press -> drag -> release
```

完成后可以：

- hover 端点/线段：黄色；
- 点击已有线段或端点：选中；
- 选中后鼠标离开：红色；
- 拖动端点：调整长度；
- 拖动线段：整体平移。

新画完的线为绿色，不会自动选中。

### 初始化

```cpp
auto measure = vtkSmartPointer<vtkLengthMeasureWidget>::New();
measure->SetInteractor(interactor);
measure->SetCurrentRenderer(renderer);

measure->SetUnitName("cm");
measure->SetUnitScale(0.1);   // world 坐标为 mm 时，*0.1 得到 cm

measure->SetDistanceChangedCallback(
  [](int index, double worldDistance, double shownDistance)
  {
    // worldDistance: 原始 world 距离
    // shownDistance: 按 UnitScale 换算后的显示距离
  });

measure->SetEnabled(1);
```

### 单位规则

- `UnitName = "px"`、`UnitScale = 1.0`：显示像素；
- `UnitName = "cm"`、`UnitScale = 0.1`：world 坐标是 mm 时显示为 cm；
- 当 `UnitName == "cm"` 且显示值小于 `1 cm` 时，标签自动显示为 `mm`。

---

## 6. 角度测量

### 交互

角度三个点为：

```text
P1 -> Center -> P2
```

操作流程：

1. 左键按下：确定 `P1`；
2. 按住左键拖动：临时 `Center` 跟随鼠标；
3. 松开左键：正式确定 `Center`；
4. 继续移动鼠标：不需要按键，`P2` 预览；
5. 再次按下左键：确定 `P2`，完成角度。

完成后可以：

- hover 角边/端点：黄色；
- 点击已有角度：选中；
- 选中后鼠标离开：红色；
- 拖动三个端点：调整角度；
- 拖动角内部：整体平移。

### 初始化

```cpp
auto angle = vtkSmartPointer<vtkAngleMeasureWidget>::New();
angle->SetInteractor(interactor);
angle->SetCurrentRenderer(renderer);

angle->SetAngleChangedCallback(
  [](int index, double angleDeg)
  {
    // angleDeg: 角度值，单位 degree
  });

angle->SetEnabled(1);
```

### 角度值

角度按三个 world 坐标直接计算：

```text
∠P1-Center-P2
```

因此：

- 缩放不改变角度；
- pan 不改变角度；
- 相机旋转不改变角度；
- 只有拖动控制点才会改变角度。

---

## 7. HU 椭圆 ROI 测量

### 数据来源

HU widget 直接读取 `vtkImageData` 的 scalar 值作为 HU 值，不额外做：

```text
RescaleSlope / RescaleIntercept
```

### 初始化：推荐只设置一次

如果图像来自 `vtkImageViewer2`，建议设置 provider：

```cpp
auto hu = vtkSmartPointer<vtkHUMeasureWidget>::New();
hu->SetInteractor(interactor);
hu->SetCurrentRenderer(renderer);

hu->SetImageDataProvider([viewer]()
{
  return viewer->GetInput();
});

hu->SetHUChangedCallback(
  [](int index, const vtkHUMeasureWidget::HUStatistics& stats)
  {
    // stats.Mean
    // stats.SD
    // stats.Min
    // stats.Max
    // stats.AreaCm2
    // stats.PixelCount
  });

hu->SetEnabled(1);
```

这样即使后续多次调用：

```cpp
viewer->SetInputData(...);
```

也不需要重新调用 `SetImageData()`。

如果数据是固定 `vtkImageData`，也可以：

```cpp
hu->SetImageData(imageData);
```

### 交互

- 左键按下并拖动：绘制椭圆外接框；
- 松开：完成 ROI 并计算统计；
- 点击 ROI：选中；
- 拖动四个角点：调整椭圆；
- 拖动 ROI 内部：整体平移。

### 统计规则

- 只统计当前切片；
- 只统计落在图像 extent 内的像素；
- ROI 完全在图像外时，只显示 `Area=... cm²`；
- ROI 部分在图像外时，HU 统计只来自图像内像素；
- `AreaCm2` 表示完整椭圆面积；
- 面积换算假设 `vtkImageData::GetSpacing()` 单位为 mm。

### 标签

HU 标签格式：

```text
Mean=... SD=...
Max=... Min=...
Area=... cm² (... px)
```

---

## 8. 删除接口

三种 widget 都提供相同接口：

```cpp
int GetSelectedMeasurement() const;
void SetSelectedMeasurement(int index);
bool DeleteSelectedMeasurement();
void DeleteAllMeasurements();
void ClearSelection();
void ClearMeasurements();
```

通常调用方不需要知道索引：

```cpp
widget->DeleteSelectedMeasurement();
```

删除全部：

```cpp
widget->DeleteAllMeasurements();
```

`bool` 返回值仅表示是否真的删除了选中项，不是索引。

---

## 9. 颜色规则

三种控件统一：

| 状态 | 颜色 |
|---|---|
| 新建 / 普通状态 | 绿色 |
| hover | 黄色 |
| 点击选中，鼠标离开 | 红色 |
| 选中后再次 hover | 黄色 |
| `SetEnabled(0)` | 清除选中，恢复绿色 |

标签统一：

```text
字体：Courier
字号：12
颜色：黄色
背景：深棕色半透明
```

---

## 10. 触摸优化

端点与线段命中区域已按触摸场景放大：

- 线段 / 角度射线命中范围：约 `20 px`；
- HU 角点命中范围：约 `24 px`；
- 端点 handle tolerance：`24`；
- 端点十字尺寸：约 `24 px`；
- 端点十字线宽：`3.0`；
- 测量线宽：`2.0`。

---

## 11. 相机同步

测量结果保存的是 **world 坐标**，相机变化不会改变测量值。

正常相机变化会自动同步。如果你使用自定义 viewer，翻转 / 旋转 / 重置相机后建议显式调用：

```cpp
measure->SyncToCamera();
angle->SyncToCamera();
hu->SyncToCamera();
```

这样可以强制刷新所有 representation，并重新渲染。

---

## 12. 设计说明

1. world 坐标是测量点的最终权威；
2. 不在相机事件中做 `world -> display -> world` 回写，否则缩放会改变测量结果；
3. 不需要手动调用 `SetImageActor()`，widget 会自动从 renderer 中查找 `vtkImageActor`；
4. 测量允许画到图像范围之外；
5. `SetEnabled(0)` 不删除测量结果，只禁用交互并清除选中状态；
6. 三种 widget 互不耦合，可以在同一 renderer 上共存，但同一时间只应启用一个。
