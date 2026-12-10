# BerthingPi

BerthingPi 是面向 **OpenCPN 5.14.2 / Plugin API 1.22** 的靠泊辅助与短时运动趋势预判插件。项目使用 C++17、wxWidgets 和 CMake，不依赖额外重型第三方库。

GitHub Actions 的 `build-windows-x86` 工作流会生成 Windows x86（32 位）完整安装包。安装包包含插件 DLL 和插件管理器元数据；源码仓库本身不提交这些编译产物。

## 下载并导入完整安装包

1. 打开仓库的 **Actions → build-windows-x86**，选择已成功完成的构建。
2. 下载构建产物 **BerthingPi-1.0.0-OpenCPN-5.14.2-Windows-x86** 并解压，得到 `.tar.gz` 安装包和 XML 元数据。
3. 在 OpenCPN 5.14.2 中进入 **Options → Plugins → Import**，选择该 `.tar.gz` 文件。
4. 导入后在插件列表中启用 **BerthingPi**。不要将 `.tar.gz` 解压后手动混放 DLL；应由插件管理器完成安装。
5. 如果导入或加载失败，检查 OpenCPN 版本、Windows x86 架构和 OpenCPN 日志。

也可以在已推送的工作流页面手动点击 **Run workflow**，重新生成安装包。

## 功能

- 配置船长、船宽、GNSS 天线纵向偏移、转心比例和 10/20/30 秒预测时长。
- 提供独立模拟演示模式，可在无 GNSS 时设置模拟船位、真航向、COG 和 SOG，检查船体、泊位及预测显示。
- 在海图上点击两点建立一条泊位参考线，支持替换、清除及重启后保留。
- 接收 `SetPositionFix` 提供的船位、COG、SOG 和磁差。
- 解析 HDT、HDG、HDM、ROT；HDG/HDM 使用语句或船位数据中的磁差转换为真航向。
- 计算船首、船尾、转心到泊位参考线的垂距，以及转心的横移速度、接近速度和预计触线时间。
- 绘制真实尺度船体、泊位线、三个参考点、垂直辅助线及带时间标注的预测轨迹。
- AUI 可停靠/浮动面板、三个工具栏按钮和 5 秒数据超时提示。

## 项目结构

- `berthingpi.h`：设置、显示数据、AUI 面板和参数对话框声明。
- `berthingpi.cpp`：面板与参数对话框实现。
- `berthingpi_pi.h`：OpenCPN 插件、船位状态、泊位与预测数据结构。
- `berthingpi_pi.cpp`：生命周期、NMEA、计算、配置、工具栏和海图叠加。
- `CMakeLists.txt`：独立源码构建脚本。

## 依赖

1. OpenCPN 5.14.2。
2. OpenCPN 官方源码的 **`Release_5.14.2`** 标签，用于取得 API 1.22 头文件。
3. 与该标签、编译器和目标架构匹配的 OpenCPN 导入库：
   - MSVC：`opencpn.lib`。
   - MinGW：`libopencpn.dll.a`。
4. CMake 3.16 或更高版本。
5. wxWidgets 3.2.x，需使用与 OpenCPN 相同的编译器、架构和运行库配置。
6. Windows MSVC 示例需要 Visual Studio 2022 的“使用 C++ 的桌面开发”组件。

注意：仅安装 OpenCPN 通常不会同时安装开发头文件和导入库。需要先取得对应源码，并按照 OpenCPN 官方构建说明生成导入库。不要用其他 OpenCPN 版本的头文件或库替代；CMake 会在配置阶段检查头文件是否声明 API 1.22。

## 编译示例

以下命令是 **x64 + Visual Studio 2022 + Release** 示例。路径必须替换为电脑上的实际路径；如果安装的是 32 位 OpenCPN，编译架构也必须改为对应的 32 位配置。

### 1. 获取指定版本源码

```powershell
git clone --branch Release_5.14.2 --depth 1 https://github.com/OpenCPN/OpenCPN.git C:\src\OpenCPN
```

按照官方说明生成 `opencpn.lib`，并准备匹配的 wxWidgets 开发文件。

### 2. 配置 BerthingPi

在 `BerthingPi` 源码目录打开 PowerShell，执行一条完整命令：

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DOCPN_ROOT=C:/src/OpenCPN -DOCPN_LIBRARY=C:/src/OpenCPN/build/Release/opencpn.lib -DwxWidgets_ROOT_DIR=C:/wxWidgets
```

其中：

- `OCPN_ROOT`：OpenCPN 5.14.2 源码目录。
- `OCPN_LIBRARY`：实际生成的 Release 导入库完整路径。
- `wxWidgets_ROOT_DIR`：wxWidgets 安装或构建目录。

如果 wxWidgets 由 OpenCPN 的构建流程管理，应使用该流程实际采用的 wxWidgets 路径，而不是另外下载一个 ABI 不兼容的版本。

### 3. 构建

```powershell
cmake --build build --config Release
```

Visual Studio 多配置生成器通常将结果放在 `build\Release\berthingpi_pi.dll`。本步骤由使用者在具备开发环境的电脑上执行；源码包本身不附带该 DLL。

## 手动加载到 OpenCPN

1. 关闭 OpenCPN。
2. 将生成的 `berthingpi_pi.dll` 复制到当前 OpenCPN 安装实际使用的 `plugins` 目录。传统 Windows 安装通常位于 `C:\Program Files\OpenCPN\plugins`，插件管理器或便携安装可能使用其他目录。
3. 启动 OpenCPN，进入 **Options → Plugins**，找到 **BerthingPi** 并启用。
4. 确认版本、目标架构和运行库一致。如果插件未出现在列表中，应检查 OpenCPN 日志、DLL 架构、依赖 DLL 和 API 版本。

本源码工程既可按上述步骤手动加载，也可通过 GitHub Actions 生成包含插件管理器元数据的完整安装包。日常安装应优先使用“下载并导入完整安装包”一节。

## 使用方法

1. 点击设置按钮，输入船舶参数：
   - **GNSS antenna offset**：天线相对船中的纵向偏移，向船首为正，单位米。
   - **Pivot ratio from bow**：从船首向船尾量取的转心比例，范围 0–1；0.33 表示距船首约三分之一船长。
   - **Draw vessel outline**：是否按真实尺度绘制船体。
2. 点击勾选图标启用靠泊模式，AUI 面板随即显示。
3. 在海图上依次点击两个点 A、B，生成有方向的泊位线 A→B。右键可取消尚未完成的第一个点。
4. 已有泊位时再次点击两点会替换原泊位；删除按钮用于清除泊位。
5. 参数和这一条泊位会写入 OpenCPN 配置，正常退出并重启后保留。

仅输入船长和船宽不会生成船体。还必须开启靠泊模式，并具有有效的真实或模拟船位及真航向；船体也会按当前海图比例绘制，缩放过小时可能不易辨认。

### 无 GNSS 的模拟演示

1. 点击第三个设置按钮，填写 **SIM latitude**、**SIM longitude**、**SIM true heading**、**SIM COG** 和 **SIM SOG**。首次打开且没有已保存模拟船位时，纬经度默认取当前海图视野中心。
2. 勾选红色的 **SIMULATION MODE - NOT FOR NAVIGATION**，点击 **OK**。插件会将海图移动到模拟船位；如果原比例过小，会自动放大到便于观察船体的比例。
3. 点击第一个勾选按钮开启靠泊模式。面板和海图左上角会显示 **SIMULATION**，并显示模拟船位、HDG、COG、SOG、船体和预测轨迹。
4. 在海图上点击两点生成泊位线后，可检查船首、船尾、转心距离及辅助线。
5. 模拟参数会保留，但模拟开关在每次重启后自动关闭，必须重新明确开启。模拟数据与接收的真实 GNSS/NMEA 状态分开保存，不能用于实际导航。

## 数据和计算约定

- 支持 `$--HDT`、`$--HDG`、`$--HDM`、`$--ROT`；带校验和的语句必须通过校验，错误语句会被忽略。
- HDG 的磁偏角、磁差和 HDM 的磁差均按东正西负修正。缺少可用磁差时，不会把磁航向冒充真航向。
- 船位必须具有有效坐标、有效 `FixTime` 且 `nSats > 0`，用于排除 OpenCPN 在 GNSS 中断后继续发送的最后已知船位。船位、航向和 ROT 超过 5 秒未收到有效更新即判为失效。ROT 失效时仍可预测，但按 ROT=0 退化为直线趋势并显示警告。
- 三个距离均计算到 **A、B 所在的无限参考线**，不是到有限线段的最近距离；面板上显示绝对值，海图上只绘制 A、B 之间的泊位线段。
- 横移速度以 A→B 参考线的右侧为正；接近速度以转心靠近参考线为正，远离为负。
- 预计触线时间按转心当前垂距除以正接近速度计算。未接近、速度过小或数据无效时显示 `--`。
- 预测从 GNSS 天线位置开始，SOG 保持不变，COG 按 ROT 随时间线性变化，每秒积分一步，并在轨迹上每 10 秒标注一次。
- 模拟模式下使用独立的固定船位、真航向、COG 和 SOG，ROT 固定为 0；面板与海图始终标注模拟状态，不会把模拟值冒充实船数据。

## 当前限制

- 所有海图绘制使用 `RenderOverlay(wxDC&, PlugIn_ViewPort*)`。当前版本未实现 `RenderGLOverlay`，也未声明 OpenGL overlay 能力；如果当前配置不触发 DC 叠加，请关闭 OpenGL 后使用。
- 使用单画布旧版 `RenderOverlay` 接口；多画布、绘制优先级和 OpenGL 支持属于后续扩展。
- 预测是短时几何外推，不是船舶动力学模型。假设短时间内 SOG、风流影响不变，并把 ROT 简化地作用于 COG；低速、急转、倒车、强风流及拖轮作用下误差可能迅速增大。
- 转心位置只是用户配置的几何参考点，不会随船速、倒车或外力动态变化。
- 暂未实现多泊位管理、泊位文件导入导出、AIS 目标靠泊计算、风流和拖轮作用力模型、告警声音。
- Android 需要单独的交叉编译和窗口适配，不能直接复用 Windows 导入库。

## 免责声明

本插件仅为靠泊辅助估算工具，不可替代瞭望、引航、ECDIS，精度受 GNSS/PPU、风流、拖轮影响。

所有距离、速度和预测结果都必须结合现场情况独立判断，不能作为唯一操纵依据。

## 官方参考

- [OpenCPN 5.14.2 Plugin API 头文件](https://github.com/OpenCPN/OpenCPN/blob/Release_5.14.2/include/ocpn_plugin.h)
- [OpenCPN 5.14.2 官方 demo_pi_sample](https://github.com/OpenCPN/OpenCPN/tree/Release_5.14.2/plugins/demo_pi_sample)
- [OpenCPN 开发者手册](https://opencpn-manuals.github.io/main/ocpn-dev-manual/0.1/plugin-devel-overview.html)
