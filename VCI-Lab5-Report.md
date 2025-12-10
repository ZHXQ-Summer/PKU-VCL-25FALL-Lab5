# VCL Lab 5: 数据可视化技术实现报告

王泽恺 2400013155 

---

## 目录

1. [概述](#概述)
2. [Task 1: 平行坐标可视化](#task-1-平行坐标可视化)
3. [Task 2: 线积分卷积流场可视化](#task-2-线积分卷积流场可视化)



---

## 概述

本 Lab 要求实现两个经典的可视化算法：

1. **平行坐标 (Parallel Coordinates)**: 用于多维数据的高效探索和交互筛选
2. **线积分卷积 (Line Integral Convolution, LIC)**: 用于矢量场的纹理化表现

两个算法都涉及**坐标变换**、**数据归一化**、**用户交互**以及**高效的数值计算**等核心概念。

---

## Task 1: 平行坐标可视化

### 1.1 算法原理

**平行坐标**是一种多维数据的可视化技术，其核心思想是：

- 将 N 个维度映射为 N 条**平行的垂直轴**
- 每条轴的刻度范围对应该维度数据的 Min-Max 值
- 每一条数据记录表示为一条**折线**，穿过所有 N 条轴，连接各轴上对应的数据值
- 通过**交互筛选（刷选/Brushing）**，用户可以在任意轴上划定范围，动态过滤数据

**核心优势**:
- 可以处理任意多维度的数据（2D、5D、10D 都可视）
- 交互直观，易于发现维度间的相关性
- 支持实时动态查询

### 1.2 实现流程

#### 步骤 1: 数据初始化 (`init` 函数)

```cpp
void init(std::vector<Car> data) {
    if(initial || data.empty()) return;
    
    // 为 7 个维度创建 axis 对象
    astate.emplace_back("cylinders", 1e9, -1e9);
    astate.emplace_back("displacement", 1e9, -1e9);
    // ... (其他 5 个维度)
    
    // 遍历所有数据找出每个维度的最大最小值
    for(auto car : data) {
        UpdateMinMax(astate[0], car.cylinders);
        UpdateMinMax(astate[1], car.displacement);
        // ... (其他维度)
    }
    
    // 初始化选择范围为全选
    for(auto &a : astate) {
        a.minselect = a.minval;
        a.maxselect = a.maxval;
    }
    initial = true;
}
```

**关键点**:
- 初始化每个轴的极值为 ±1e9，便于在循环中更新
- 这一步只需执行一次（通过 `initial` 标记防止重复）

#### 步骤 2: 坐标规范化 (`Normalize` 函数)

将数据值从 `[Min, Max]` 映射到 `[0, 1]`，便于后续的屏幕坐标计算。

$$\text{Norm} = \frac{\text{Value} - \text{Min}}{\text{Max} - \text{Min}}$$

```cpp
float Normalize(const axis& ax, float val) {
    if (ax.maxval == ax.minval) return 0.5f; // 防止除零
    return (val - ax.minval) / (ax.maxval - ax.minval);
}
```

#### 步骤 3: 交互更新 (`update` 函数)

**布局计算**: 将 7 条轴均匀分布在画布宽度上

```cpp
for (int i = 0; i < numAxes; ++i) {
    float t = (float)i / (numAxes - 1);
    astate[i].screenXPct = mx + t * (1.0f - 2.0f * mx);
}
```

**交互检测**: 

1. **命中测试 (Hit Testing)**
   - 计算鼠标 X 坐标与每条轴的距离
   - 如果距离 < 5%，认为击中该轴

2. **点击重置 (Click)**
   - 单击某轴 → 重置该轴的筛选范围为全选

3. **拖拽刷选 (Drag)**
   - 保存鼠标按下时的 Y 坐标 (`DraggingStartPoint`)
   - 在拖动过程中，实时计算从起点到当前点的 Y 区间
   - 将屏幕 Y 坐标**反向映射**回数据值

#### 关键: 屏幕坐标 ↔ 数据值的映射

**正向映射** (数据 → 屏幕):
$$Y_{\text{screen}} = (1.0 - \text{Margin}) - \text{Norm} \times \text{Height}$$

**反向映射** (屏幕 → 数据):
$$\text{Norm} = \frac{(1.0 - \text{Margin}) - Y_{\text{screen}}}{\text{Height}}$$

```cpp
float ScreenYToValue(const axis& ax, float yPct, float marginPct) {
    float heightPct = 1.0f - 2.0f * marginPct;
    float norm = (1.0f - marginPct - yPct) / heightPct;
    norm = std::max(0.0f, std::min(1.0f, norm)); // Clamp to [0, 1]
    return ax.minval + norm * (ax.maxval - ax.minval);
}
```

**为什么这样设计?**
- 屏幕坐标 Y=0 在**顶部**，Y=1 在**底部**
- 数据值大的数据（如 MPG=50）通常希望显示在**上方**
- 因此需要 $1 - \text{Norm}$ 的反转

#### 步骤 4: 渲染 (`paint` 函数)

**双层渲染策略**：

1. **背景层** (`DrawLines(false)`): 绘制所有**未被选中**的线条（灰色，半透明）
2. **前景层** (`DrawLines(true)`): 绘制所有**满足所有轴条件**的线条（蓝色，不透明）

```cpp
auto DrawLines = [&](bool drawSelected) {
    for (const auto& car : data) {
        // AND 逻辑：检查车的所有维度是否都在选择范围内
        bool isSelected = true;
        for (int i = 0; i < astate.size(); ++i) {
            float val = GetCarValue(car, i);
            if (!astate[i].IsSelected(val)) {
                isSelected = false;
                break;
            }
        }
        
        if (drawSelected != isSelected) continue; // 跳过不符合本轮的线
        
        // 绘制该车辆对应的折线
        for (int i = 0; i < astate.size() - 1; ++i) {
            float val1 = GetCarValue(car, i);
            float val2 = GetCarValue(car, i + 1);
            // ... 计算屏幕坐标并绘制线段
        }
    }
};
```

**UI 元素**:
- 黑色垂直轴线
- 轴名称标签
- 红色矩形框显示当前筛选范围

### 1.3 性能优化

```cpp
bool PaintParallelCoordinates(...) {
    static CoordinateStates states; // 保持状态
    states.init(data);              // 仅首次初始化
    
    bool stateChanged = states.update(proxy, width, height);
    
    // 性能优化：无变化时跳过重绘
    if (!force && !stateChanged) {
        return false;
    }
    
    states.paint(input, data);
    return true;
}
```

**关键**: `update` 函数只在交互发生时返回 `true`，其他帧可以复用上一帧的画面。

---

## Task 2: 线积分卷积流场可视化

### 2.1 算法原理

**线积分卷积 (LIC)** 是一种通过沿着**流线**方向对白噪声进行卷积，生成具有**流动感**的纹理。

**核心思想**:
1. 给定一个矢量场 (如风速场、磁场)
2. 对于图像中的每一像素，追踪通过该像素的**流线** (Streamline)
3. 在流线上沿着矢量方向和反方向收集**噪声纹理**的值
4. 使用**卷积核**（如 Hanning 窗）对这些值进行加权平均
5. 结果：噪声沿流线方向被**平滑**，垂直于流线方向保持随机，形成条纹效果

**视觉效果**: 观者能清晰看到流线的走向和流动的强弱

### 2.2 实现流程

#### 步骤 1: 流线追踪 (Streamline Tracing)

最关键的是计算从像素出发沿矢量方向走到下一个**网格边界**需要的时间步长。

**DDA (Digital Differential Analyzer) 算法**:

```cpp
// 假设当前位置是 (x, y)，速度向量是 (dx, dy)
// 计算到下一个整数网格边界的时间 dt

float dt_x = 1e9f; // 到达下一条垂直线的时间
float dt_y = 1e9f; // 到达下一条水平线的时间

if (dy > 0) {
    dt_y = (std::floor(y) + 1.0f - y) / dy;
} else if (dy < 0) {
    dt_y = (y - (std::ceil(y) - 1.0f)) / -dy;
}

if (dx > 0) {
    dt_x = (std::floor(x) + 1.0f - x) / dx;
} else if (dx < 0) {
    dt_x = (x - (std::ceil(x) - 1.0f)) / -dx;
}

float dt = std::min(dt_x, dt_y); // 取最小值：先碰到的边界

// 移动到下一个网格交点
x += dx * dt;
y += dy * dt;
```

**为什么用 DDA?**
- 保证每一步正好穿过一个像素网格
- 避免漏掉流线经过的任何像素
- 相比固定步长，数值更稳定

#### 步骤 2: 正向和反向追踪

对每一个像素 `(i, j)`：

1. **正向追踪** (`k = 0 to step-1`):
   - 从 `(i, j)` 出发，沿着矢量方向走
   - 每一步采样一个噪声值，用卷积核加权累加

2. **反向追踪** (`k = 1 to step-1`):
   - 从 `(i, j)` 出发，沿着**反向**矢量走
   - 同样累加加权的噪声值

```cpp
float x = (float)i + 0.5f; // 从像素中心出发
float y = (float)j + 0.5f;

glm::vec3 fn = glm::vec3(0.0f); // 正向累积
float fa = 0.0f;

for(int k = 0; k < step; k++) {
    // 获取当前位置的矢量
    float dx = field.At(int(x), int(y))[0];
    float dy = field.At(int(x), int(y))[1];
    
    // 归一化（只关心方向）
    float mag = std::sqrt(dx*dx + dy*dy);
    if(mag < 1e-6) break; // 零向量停止
    dx /= mag;
    dy /= mag;
    
    // DDA 步长计算
    // ... (如上)
    
    // 移动位置
    x += dx * dt;
    y += dy * dt;
    
    // 卷积核权重
    float weight = std::pow(std::cos(t + 0.46f * (float)k), 2.0f);
    
    // 累加采样值
    fn += noise.At((int)x, (int)y) * weight;
    fa += weight;
}
```

#### 步骤 3: 卷积核设计

使用 **余弦平方** 函数作为卷积核：

$$w(k) = \cos^2(t + 0.46 \times k)$$

**特点**:
- 周期性的权重：中间最高（1.0），两端接近 0
- 参数 `0.46` 控制衰减速度


#### 步骤 4: 结果归一化

```cpp
output.At(i, j) = (fn + bn) / (fa + ba);
```

将加权和除以权重总和，得到最终的灰度值。




---

## 实验结果与观察

### 平行坐标可视化结果

- **初始状态**: 显示所有 398 辆车的数据，7 条平行轴展示不同属性
- ![alt text](build/windows/x64/release/a.png)
- **交互功能**: 
  - 拖拽任意轴上的范围可动态筛选
  - 单击轴可重置该轴的筛选
  - 选中的车辆用蓝色突出显示
  - 未选中的车辆用浅灰色作为背景
![alt text](build/windows/x64/release/b.png)
### 线积分卷积效果

- **风格**: 白噪声沿着流线被平滑，形成流线痕迹

![alt text](build/windows/x64/release/c.png)
![alt text](build/windows/x64/release/d.png)

---

