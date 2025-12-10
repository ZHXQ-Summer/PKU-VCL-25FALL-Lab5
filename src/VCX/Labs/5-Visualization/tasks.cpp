#include "Labs/5-Visualization/tasks.h"

#include <numbers>
#include<cmath>
using VCX::Labs::Common::ImageRGB;
namespace VCX::Labs::Visualization {
    struct axis{
        std::string name;
        float minval;
        float maxval;
        float minselect;
        float maxselect;
        int screenX; 
        float screenXPct;
        axis(std::string n, float minV, float maxV) 
            : name(n), minval(minV), maxval(maxV), minselect(minV), maxselect(maxV), screenX(0) {}
        bool IsSelected(float val) const {
            return val >= minselect && val <= maxselect;
        }
    };
    struct CoordinateStates {
        // your code here
        std::vector<axis> astate;
        bool initial=false;
        int activeaxis=-1;
        const int margin=50;
        void UpdateMinMax(axis& ax, float val) {
        if (val < ax.minval) ax.minval = val;
        if (val > ax.maxval) ax.maxval = val;
        }
        float GetCarValue(const Car& car, int axisIdx) {
                switch(axisIdx) {
                    case 0: return car.cylinders;
                    case 1: return car.displacement;
                    case 2: return car.horsepower;
                    case 3: return car.acceleration;
                    case 4: return car.year;
                    case 5: return car.weight;
                    case 6: return car.mileage;
                }
                return 0.0f;
        }
        void init(std::vector<Car> data){
            if(initial||data.empty()){
                return;
            }
            astate.emplace_back("cylinders", 1e9, -1e9);
            astate.emplace_back("displacement", 1e9, -1e9);
            astate.emplace_back("horsepower", 1e9, -1e9);
            astate.emplace_back("acceleration", 1e9, -1e9);
            astate.emplace_back("year", 1e9, -1e9);
            astate.emplace_back("weight", 1e9, -1e9);
            astate.emplace_back("mileage", 1e9, -1e9);
            for(auto car : data){
                UpdateMinMax(astate[0], car.cylinders);
                UpdateMinMax(astate[1], car.displacement);
                UpdateMinMax(astate[2], car.horsepower);
                UpdateMinMax(astate[3], car.acceleration);
                UpdateMinMax(astate[4], car.year);
                UpdateMinMax(astate[5], car.weight);
                UpdateMinMax(astate[6], car.mileage);
            }
            for(auto &a:astate){
                a.minselect=a.minval;
                a.maxselect=a.maxval;
            }
            initial=true;
            return;
        }
        float Normalize(const axis& ax, float val) {
            if (ax.maxval == ax.minval) return 0.5f;
            return (val - ax.minval) / (ax.maxval - ax.minval);
        }
    // 将屏幕 Y 百分比转换为数据值 (反向映射)
    // 屏幕: Top(0) -> Bottom(1). 
    // 映射逻辑: Y_screen = (1 - Margin) - Norm * Height
    // Norm = ((1 - Margin) - Y_screen) / Height
        float ScreenYToValue(const axis& ax, float yPct, float marginPct) {
            float heightPct = 1.0f - 2.0f * marginPct;
            float norm = (1.0f - marginPct - yPct) / heightPct;
            norm = std::max(0.0f, std::min(1.0f, norm));
            return ax.minval + norm * (ax.maxval - ax.minval);
        }
        bool update(InteractProxy proxy,int height,int width){
            bool change=false;
            float mx=(float)margin/width;
            float my=(float)margin/height;
            int numAxes = astate.size();
            if (numAxes < 2) return false;
            for (int i = 0; i < numAxes; ++i) {
            // 在 [margin, 1-margin] 之间均匀分布
                float t = (float)i / (numAxes - 1);
                astate[i].screenXPct =mx + t * (1.0f - 2.0f * mx);
                astate[i].screenX = (int)(astate[i].screenXPct * width);
            }
            if(proxy.IsHovering()){
                glm::vec2 mouse = proxy.MousePos();
                if(proxy.IsClicking(true)||(proxy.IsDragging(true) && activeaxis == -1)){
                    float th=0.05f;
                    int target=-1;
                    for (int i = 0; i < numAxes; ++i) {
                        float dist = std::abs(mouse.x - astate[i].screenXPct);
                        if (dist < th) {
                            th = dist;
                            target = i;
                        }
                    }
                    if (target != -1) {
                        activeaxis = target;
                        // 如果是单击，重置该轴的选择
                        if (proxy.IsClicking(true)) {
                            astate[activeaxis].minselect = astate[activeaxis].minval;
                            astate[activeaxis].maxselect = astate[activeaxis].maxval;
                            change = true;
                            activeaxis = -1; // 单击立即结束
                        }
                    }
                }
                if (proxy.IsDragging(true) && activeaxis != -1) {
                    glm::vec2 start = proxy.DraggingStartPoint(true);
                    glm::vec2 current = mouse;
                    // 计算 Y 方向的区间
                    float y1 = start.y;
                    float y2 = current.y;
                    if (y1 > y2) std::swap(y1, y2);
                    // 映射回数值
                    // 注意：屏幕上方(Y小)对应数值大，屏幕下方(Y大)对应数值小
                    // 所以 y1(上方) 对应 maxSelect, y2(下方) 对应 minSelect
                    float val1 = ScreenYToValue(astate[activeaxis], y1, my);
                    float val2 = ScreenYToValue(astate[activeaxis], y2, my);
                    if (val1 > val2) std::swap(val1, val2);
                    astate[activeaxis].minselect = val1;
                    astate[activeaxis].maxselect = val2;
                    change = true;
                }

                if (!proxy.IsDragging(true) && !proxy.IsClicking(true)) {
                    activeaxis = -1;
                }
            }
            return change;
        }
        void paint(Common::ImageRGB & input,std::vector<Car> const & data){
            float marginPctY = (float)margin / input.GetSizeY();
            float drawHeight = 1.0f - 2.0f * marginPctY;
            SetBackGround(input, glm::vec4(1.0f, 1.0f, 1.0f, 1.0f)); // 白色背景
            auto DrawLines = [&](bool drawSelected) {
                for (const auto& car : data) {
                    // 检查该车是否被选中 (AND 逻辑)
                    bool isSelected = true;
                    for (int i = 0; i < (int)astate.size(); ++i) {
                        float val = GetCarValue(car, i);
                        if (!astate[i].IsSelected(val)) {
                            isSelected = false;
                            break;
                        }
                    }

                    if (drawSelected != isSelected) continue;

                    // 设置颜色
                    glm::vec4 color;
                    if (isSelected) {
                        // 简单的基于第一列数据的颜色映射，增加视觉效果
                        // float hue = Normalize(astate[0], GetCarValue(car, 0)); 
                        color = glm::vec4(0.0f, 0.4f, 0.8f, 0.6f); // 选中：半透明蓝色
                    } else {
                        color = glm::vec4(0.85f, 0.85f, 0.85f, 0.3f); // 未选中：很淡的灰色
                    }
                    
                    // 绘制多段线
                    for (int i = 0; i < (int)astate.size() - 1; ++i) {
                        float val1 = GetCarValue(car, i);
                        float val2 = GetCarValue(car, i + 1);

                        float norm1 = Normalize(astate[i], val1);
                        float norm2 = Normalize(astate[i + 1], val2);

                        // 计算 Y 坐标 (Y=0 是顶部，所以用 1 - norm)
                        // Y = TopMargin + (1 - Norm) * DrawHeight 
                        // 实际上更简单的写法：BottomMargin - Norm * DrawHeight
                        // 这里用：CanvasTop + Margin + (1.0 - norm) * Height
                        // 为了符合常规坐标系(下大上小)：
                        float y1 = (1.0f - marginPctY) - norm1 * drawHeight;
                        float y2 = (1.0f - marginPctY) - norm2 * drawHeight;

                        DrawLine(input, color, 
                                glm::vec2(astate[i].screenXPct, y1), 
                                glm::vec2(astate[i+1].screenXPct, y2), 
                                1.0f);
                    }
                }
            };

            DrawLines(false); // 背景层
            DrawLines(true);  // 前景层
        for (const auto& ax : astate) {
                // 画轴线
                DrawLine(input, glm::vec4(0, 0, 0, 1), 
                        glm::vec2(ax.screenXPct, marginPctY), 
                        glm::vec2(ax.screenXPct, 1.0f - marginPctY), 2.0f);
                
                // 画标题
                float textY = marginPctY - 0.03f;
                if (textY < 0.001f) textY = 0.001f; // 防止越界
                PrintText(input, glm::vec4(0, 0, 0, 1), 
                        glm::vec2(ax.screenXPct - 0.01f, textY), 
                        0.015f, ax.name);

                // 画选中范围 (Brush)
                if (ax.minselect > ax.minval || ax.maxselect < ax.maxval) {
                    float normMin = Normalize(ax, ax.minselect);
                    float normMax = Normalize(ax, ax.maxselect);
                    float yHigh = (1.0f - marginPctY) - normMax * drawHeight;
                    float yLow = (1.0f - marginPctY) - normMin * drawHeight;
                    // 画一个半透明矩形表示选中区
                    DrawRect(input, glm::vec4(1, 0, 0, 1), 
                            glm::vec2(ax.screenXPct - 0.005f, yHigh), 
                            glm::vec2(0.01f,std::abs( yLow - yHigh)), 2.0f);
                }
            }
        }
    };

    bool PaintParallelCoordinates(Common::ImageRGB & input, InteractProxy const & proxy, std::vector<Car> const & data, bool force) {
        static CoordinateStates states;
        states.init(data);
        // 处理交互并判断是否需要重绘
        bool stateChanged = states.update(proxy, input.GetSizeX(), input.GetSizeY());
        if (!force && !stateChanged) {
            return false;
        }
        states.paint(input, data);
        return true;
    }

    void LIC(ImageRGB & output, Common::ImageRGB const & noise, VectorField2D const & field, int const & step) {
        // your code here
        int m=noise.GetSizeX();
        int n=noise.GetSizeY();
        float t=0;
        SetBackGround(output, glm::vec4(0));
        for(int i=0;i<m;i++){
            for(int j=0;j<n;j++){
                float x=i;
                float y=j;
                glm::vec3 fn={0.0f,0.0f,0.0f};
                float fa=0.0f;
                for(int k=0;k<step;k++){
                    float dx = field.At(int(x), int(y))[0];
                    float dy = field.At(int(x), int(y))[1];
                    float dt_x=0;
                    float dt_y=0;
                    float dt   = 0;
                    if(dy>0){
                        dt_y=(floor(y)+1-y)/dy;
                    }
                    else if(dy<0){
                        dt_y=(ceil(y)-1-y)/dy;
                    }
                    if(dx>0){
                        dt_x=(floor(x)+1-x)/dx;
                    }
                    else if(dx<0){
                        dt_x=(ceil(x)-1-x)/dx;
                    }
                    dt=std::min(dt_x,dt_y);
                    x = std::min(std::max(x + dx * dt, float(0)), float(m - 1));
                    y = std::min(std::max(y + dy * dt, float(0)), float(n - 1));

                    float weight = pow(cos(t + 0.46 * (float) k), 2);
                    fn += noise.At(int(x), int(y)) * weight;
                    fa += weight;
                }
                x=i;
                y=j;
                glm::vec3 bn={0.0f,0.0f,0.0f};
                float ba=0.0f;
                for(int k=1;k<step;k++){
                    float dx = -field.At(int(x), int(y))[0];
                    float dy = -field.At(int(x), int(y))[1];
                    float dt_x=0;
                    float dt_y=0;
                    float dt   = 0;
                    if(dy>0){
                        dt_y=(floor(y)+1-y)/dy;
                    }
                    else if(dy<0){
                        dt_y=(ceil(y)-1-y)/dy;
                    }
                    if(dx>0){
                        dt_x=(floor(x)+1-x)/dx;
                    }
                    else if(dx<0){
                        dt_x=(ceil(x)-1-x)/dx;
                    }
                    dt=std::min(dt_x,dt_y);
                    x = std::min(std::max(x + dx * dt, float(0)), float(m - 1));
                    y = std::min(std::max(y + dy * dt, float(0)), float(n - 1));
                    float weight = pow(cos(t + 0.46 * (float) k), 2);
                    bn += noise.At(int(x), int(y)) * weight;
                    ba += weight;
                }
                output.At(i,j)=(fn+bn)/(fa+ba);
            }
        }
    }
}; // namespace VCX::Labs::Visualization