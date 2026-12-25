/* v3.1.0: macOS-style menu labels for the foreground app (every item is a keyboard shortcut, so nothing runs in the background) */
static void SbDraw(HWND h);
#define MD_APPMENU_MAX 16
static RECT g_mmR[MD_APPMENU_MAX]; static int g_mmId[MD_APPMENU_MAX], g_mmN;
static HWND g_mmFg; static HWINEVENTHOOK g_mmHook; static WCHAR g_mmExe[MAX_PATH], g_mmName[64]; static int g_mmKind;   /* 0 general, 1 browser, 2 explorer */
static const WCHAR *g_mmTitle[MD_APPMENU_MAX] = { L"", L"文件", L"编辑", L"显示", L"前往", L"历史记录", L"个人收藏", L"标签页", L"窗口" };
/* v3.3.1: 应用菜单增强——常用软件显示它自己的功能区选项卡（如图），点开后列出该选项卡下的常用命令。
   全部通过发送快捷键实现，不注入进程、不常驻后台；未收录的选项卡会明确提示，不猜快捷键。 */
typedef struct { const WCHAR *label; const WCHAR *spec; } MdTab;
typedef struct { const WCHAR *exe; const MdTab *tabs; int n; } MdApp;
static const MdTab g_tabWord[] = {
    { L"文件", L"新建|Ctrl+N;打开|Ctrl+O;保存|Ctrl+S;另存为|F12;-;打印|Ctrl+P;打印预览|Ctrl+Alt+I;-;关闭|Ctrl+W" },
    { L"开始", L"剪切|Ctrl+X;复制|Ctrl+C;粘贴|Ctrl+V;选择性粘贴|Ctrl+Alt+V;格式刷|Ctrl+Shift+C;-;加粗|Ctrl+B;斜体|Ctrl+I;下划线|Ctrl+U;上标|Ctrl+Shift+=;下标|Ctrl+Shift+-;增大字号|Ctrl+Shift+>;减小字号|Ctrl+Shift+<;更改大小写|Shift+F3;清除格式|Ctrl+Space;字体对话框|Ctrl+D;-;左对齐|Ctrl+L;居中|Ctrl+E;右对齐|Ctrl+R;两端对齐|Ctrl+J;单倍行距|Ctrl+1;1.5 倍行距|Ctrl+5;双倍行距|Ctrl+2;增加缩进|Ctrl+M;减少缩进|Ctrl+Shift+M;显示编辑标记|Ctrl+Shift+8;-;标题 1|Ctrl+Alt+1;标题 2|Ctrl+Alt+2;标题 3|Ctrl+Alt+3;正文样式|Ctrl+Shift+N;-;查找|Ctrl+F;替换|Ctrl+H;定位|Ctrl+G;全选|Ctrl+A" },
    { L"插入", L"插入图片|Alt+N P;插入图表|Alt+N C;插入表格|Alt+N T;-;插入超链接|Ctrl+K;插入书签|Ctrl+Shift+F5;-;插入脚注|Ctrl+Alt+F;插入尾注|Ctrl+Alt+D;插入批注|Ctrl+Alt+M;-;插入分页符|Ctrl+Enter;插入换行符|Shift+Enter;插入日期|Alt+Shift+D;插入时间|Alt+Shift+T;插入域|Ctrl+F9;插入公式|Alt+=" },
    { L"绘制", L"绘图画布|Alt+N W;墨迹高亮|Alt+N H" },
    { L"设计", L"文档格式|Alt+G;主题|Alt+G T;页面颜色|Alt+G C" },
    { L"布局", L"页边距|Alt+P M;纸张方向|Alt+P O;纸张大小|Alt+P S;分栏|Alt+P C;行号|Alt+P L N;段落缩进|Alt+P I;行距|Alt+P S P" },
    { L"引用", L"插入脚注|Ctrl+Alt+F;插入尾注|Ctrl+Alt+D;-;更新目录|F9;更新字段|F9;-;标记引文|Alt+S M A;插入题注|Alt+S P" },
    { L"审阅", L"拼写检查|F7;同义词库|Shift+F7;字数统计|Ctrl+Shift+G;-;新建批注|Ctrl+Alt+M;修订|Ctrl+Shift+E;-;下一条批注|Alt+R T N;上一条批注|Alt+R T P" },
    { L"视图", L"阅读视图|Alt+W F;页面视图|Alt+Ctrl+P;大纲视图|Alt+Ctrl+O;草稿视图|Alt+Ctrl+N;-;打印预览|Ctrl+Alt+I;拆分窗口|Ctrl+Alt+S;-;全文显示比例|Alt+W Q" },
    { L"开发工具", L"Visual Basic|Alt+F11;宏|Alt+F8;录制宏|Alt+L R" }
};
static const MdTab g_tabExcel[] = {
    { L"文件", L"新建|Ctrl+N;打开|Ctrl+O;保存|Ctrl+S;另存为|F12;-;打印|Ctrl+P;-;关闭|Ctrl+W" },
    { L"开始", L"剪切|Ctrl+X;复制|Ctrl+C;粘贴|Ctrl+V;选择性粘贴|Ctrl+Alt+V;-;加粗|Ctrl+B;斜体|Ctrl+I;下划线|Ctrl+U;字体对话框|Ctrl+Shift+F;-;常规格式|Ctrl+Shift+~;货币格式|Ctrl+Shift+$;百分比格式|Ctrl+Shift+%;日期格式|Ctrl+Shift+#;时间格式|Ctrl+Shift+@;千位分隔|Ctrl+Shift+!;科学计数|Ctrl+Shift+^;-;合并后居中|Alt+H M C;设置单元格格式|Ctrl+1;-;插入单元格|Ctrl+Shift++;删除单元格|Ctrl+--;-;查找|Ctrl+F;替换|Ctrl+H;定位|Ctrl+G;全选|Ctrl+A" },
    { L"插入", L"数据透视表|Alt+N V;推荐的数据透视表|Alt+N S;-;插入图表|Alt+F1;插入函数|Shift+F3;插入表格|Ctrl+T;-;插入图片|Alt+N P;插入超链接|Ctrl+K;-;插入批注|Shift+F2" },
    { L"公式", L"插入函数|Shift+F3;自动求和|Alt+=;-;显示公式|Ctrl+`;-;计算工作表|F9;计算整个工作簿|Ctrl+Alt+F9;-;名称管理器|Ctrl+F3" },
    { L"数据", L"筛选|Ctrl+Shift+L;升序排序|Alt+A S A;降序排序|Alt+A S D;-;组合|Alt+Shift+Right;取消组合|Alt+Shift+Left;-;刷新全部|Ctrl+Alt+F5" },
    { L"审阅", L"拼写检查|F7;新建批注|Shift+F2;-;保护工作表|Alt+R P S;保护工作簿|Alt+R P W;-;显示批注|Alt+R T S" },
    { L"视图", L"冻结窗格|Alt+W F F;取消冻结|Alt+W F U;-;页面布局视图|Alt+W L;分页预览|Alt+W I;普通视图|Alt+W N;-;全屏|Ctrl+Shift+F1;显示比例|Alt+W Q" }
};
static const MdTab g_tabPpt[] = {
    { L"文件", L"新建|Ctrl+N;打开|Ctrl+O;保存|Ctrl+S;另存为|F12;-;打印|Ctrl+P;-;关闭|Ctrl+W" },
    { L"开始", L"新建幻灯片|Ctrl+M;复制幻灯片|Ctrl+D;-;剪切|Ctrl+X;复制|Ctrl+C;粘贴|Ctrl+V;选择性粘贴|Ctrl+Alt+V;格式刷|Ctrl+Shift+C;动画刷|Alt+Shift+C;-;加粗|Ctrl+B;斜体|Ctrl+I;下划线|Ctrl+U;字号增大|Ctrl+Shift+>;字号减小|Ctrl+Shift+<;-;查找|Ctrl+F;替换|Ctrl+H;-;左对齐|Ctrl+L;居中|Ctrl+E;右对齐|Ctrl+R" },
    { L"插入", L"新建幻灯片|Ctrl+M;插入图片|Alt+N P;插入图表|Alt+N C;插入表格|Alt+N T;插入超链接|Ctrl+K;-;插入日期和时间|Alt+N D;插入幻灯片编号|Alt+N S H" },
    { L"设计", L"幻灯片大小|Alt+G S;主题|Alt+G T;设置背景格式|Alt+G B B" },
    { L"切换", L"切换窗格|Alt+K T;-;应用到全部|Alt+K A" },
    { L"动画", L"动画窗格|Alt+A C;预览动画|Alt+A P;动画刷|Alt+Shift+C" },
    { L"幻灯片放映", L"从头开始放映|F5;从当前幻灯片开始放映|Shift+F5;结束放映|Esc;-;设置幻灯片放映|Alt+S S;隐藏幻灯片|Alt+S H" },
    { L"审阅", L"拼写检查|F7;新建批注|Ctrl+Alt+M;-;下一条批注|Alt+R T N;上一条批注|Alt+R T P" },
    { L"视图", L"幻灯片浏览|Alt+W I;备注页|Alt+W N;阅读视图|Alt+W R;普通视图|Alt+W L;-;幻灯片母版|Alt+W M;显示比例|Alt+W Q" }
};
static const MdTab g_tabPs[] = {
    { L"文件", L"新建|Ctrl+N;打开|Ctrl+O;关闭|Ctrl+W;-;存储|Ctrl+S;存储为|Ctrl+Shift+S;存储为 Web 所用格式|Ctrl+Alt+Shift+S;导出为|Ctrl+Alt+Shift+W;-;打印|Ctrl+P;-;退出|Ctrl+Q" },
    { L"编辑", L"还原|Ctrl+Z;重做|Ctrl+Shift+Z;切换还原/重做|Ctrl+Alt+Z;-;剪切|Ctrl+X;拷贝|Ctrl+C;合并拷贝|Ctrl+Shift+C;粘贴|Ctrl+V;原位粘贴|Ctrl+Shift+V;清除|BackSpace;-;填充|Shift+F5;描边|Alt+E S;-;自由变换|Ctrl+T;再次变换|Ctrl+Shift+T;-;定义图案|Alt+E N;首选项|Ctrl+K" },
    { L"图像", L"色阶|Ctrl+L;曲线|Ctrl+M;色相/饱和度|Ctrl+U;去色|Ctrl+Shift+U;反相|Ctrl+I;黑白|Alt+Shift+Ctrl+B;匹配颜色|Alt+I A M;-;图像大小|Ctrl+Alt+I;画布大小|Ctrl+Alt+C;-;图像旋转 180 度|Alt+I E 1;顺时针 90 度|Alt+I E 9;逆时针 90 度|Alt+I E 0;-;裁切|Alt+I P;显示全部|Alt+I V" },
    { L"图层", L"新建图层|Ctrl+Shift+N;通过拷贝的图层|Ctrl+J;通过剪切的图层|Ctrl+Shift+J;图层编组|Ctrl+G;取消图层编组|Ctrl+Shift+G;-;前移一层|Ctrl+];后移一层|Ctrl+[;置为顶层|Ctrl+Shift+];置为底层|Ctrl+Shift+[;-;向下合并|Ctrl+E;合并可见图层|Ctrl+Shift+E;盖印可见图层|Ctrl+Alt+Shift+E;-;创建剪贴蒙版|Ctrl+Alt+G;图层蒙版|Alt+L M;-;图层样式|Alt+L Y" },
    { L"选择", L"全部|Ctrl+A;取消选择|Ctrl+D;重新选择|Ctrl+Shift+D;反选|Ctrl+Shift+I;所有图层|Ctrl+Alt+A;-;色彩范围|Alt+S C;-;羽化|Shift+F6;变换选区|Alt+S T;-;存储选区|Alt+S S;载入选区|Alt+S O" },
    { L"滤镜", L"上次滤镜操作|Ctrl+F;渐隐滤镜|Ctrl+Shift+F;-;滤镜库|Alt+T F;Camera Raw 滤镜|Ctrl+Shift+A;-;消失点|Alt+Ctrl+V" },
    { L"视图", L"放大|Ctrl++;缩小|Ctrl+-;适合屏幕|Ctrl+0;实际像素|Ctrl+1;-;标尺|Ctrl+R;参考线|Ctrl+;;网格|Ctrl+';-;显示额外内容|Ctrl+H;对齐|Ctrl+Shift+;;对齐到参考线|Alt+V S R" },
    { L"窗口", L"动作|Alt+F9;图层|F7;信息|F8;颜色|F6;画笔|F5;-;字符|Alt+W C C;段落|Alt+W P;-;历史记录|Alt+W H;导航器|Alt+W N" },
    { L"工具", L"移动|V;选框|M;套索|L;对象选择/魔棒|W;裁剪|C;吸管|I;污点修复|J;画笔|B;仿制图章|S;历史记录画笔|Y;橡皮擦|E;渐变/油漆桶|G;减淡/加深/海绵|O;钢笔|P;文字|T;路径选择|A;形状|U;抓手|H;缩放|Z;旋转视图|R;-;切换前景/背景色|X;默认前景背景色|D;快速蒙版|Q;画笔大小|] / [;用前景色填充|Alt+Backspace" }
};
static const MdTab g_tabLr[] = {
    { L"文件", L"导入…|Ctrl+Shift+I;导出…|Ctrl+Shift+E;以上次设置导出|Ctrl+Alt+Shift+E;在 Photoshop 中编辑|Ctrl+E;用其它编辑器编辑|Ctrl+Alt+E;打开目录|Ctrl+O;-;HDR 合并|Ctrl+H;全景合并|Ctrl+M;增强…|Ctrl+Alt+I;联机拍摄|F12;打印…|Ctrl+P" },
    { L"编辑", L"还原|Ctrl+Z;重做|Ctrl+Shift+Z;全选|Ctrl+A;取消选择|Ctrl+D;首选项…|Ctrl+,;目录设置…|Ctrl+Alt+,;-;复制修改照片设置|Ctrl+Shift+C;粘贴修改照片设置|Ctrl+Shift+V;粘贴上一次的设置|Ctrl+Alt+V;-;同步设置…|Ctrl+Shift+S;同步设置（不弹窗）|Ctrl+Alt+S;匹配总曝光|Ctrl+Alt+Shift+M" },
    { L"图库", L"网格视图|G;放大视图|E;比较视图|C;筛选视图|N;人物视图|O;修改照片模块|D;-;新建文件夹|Ctrl+Shift+N;新建收藏夹|Ctrl+N;添加到快速收藏夹|B;显示快速收藏夹|Ctrl+B;-;虚拟副本|Ctrl+';在资源管理器中显示|Ctrl+R;重命名照片|F2;-;标记为留用|P;标记为排除|X;取消标记|U;星级 1-5|1-5;颜色标签 6-9|6-9;-;删除被排除的照片|Ctrl+Backspace;从目录中移除|Alt+Backspace" },
    { L"修改照片", L"转为黑白|V;自动色调|Ctrl+U;自动白平衡|Ctrl+Shift+U;复位全部设置|Ctrl+Shift+R;-;复制设置|Ctrl+Shift+C;粘贴设置|Ctrl+Shift+V;粘贴上一次|Ctrl+Alt+V;同步设置|Ctrl+Shift+S;自动同步|Ctrl+Alt+Shift+A;-;新建快照|Ctrl+N;新建预设|Ctrl+Shift+N;新建预设文件夹|Ctrl+Alt+N;视图选项…|Ctrl+J" },
    { L"工具", L"白平衡选择器|W;裁剪|R;锁定长宽比|A;裁剪网格叠加|O;横竖切换|X;复位裁剪|Ctrl+Alt+R;-;污点修复|Q;蒙版面板|Shift+W;调整画笔|K;渐变滤镜|M;径向滤镜|Shift+M;亮度范围|Shift+Q;-;画笔大小|] / [;画笔羽化|Shift+] / Shift+[;切换画笔 A/B|/;显示调整图钉|H;显示剪切警告|J;-;向左旋转|Ctrl+[;向右旋转|Ctrl+]" },
    { L"视图", L"全屏预览|F;切换屏幕模式|Ctrl+Shift+F;标准屏幕模式|Ctrl+Alt+F;隐藏侧面板|Tab;隐藏所有面板|Shift+Tab;工具栏|T;-;信息叠加|I;显示信息叠加|Ctrl+I;缩放 100%|Ctrl+Alt+0;放大|Ctrl+=;缩小|Ctrl+-;-;前后对比 左右|Y;前后对比 上下|Alt+Y;前后对比 拆分|Shift+Y;放大视图缩放|Z" },
    { L"模块", L"图库|Ctrl+Alt+1;修改照片|Ctrl+Alt+2;地图|Ctrl+Alt+3;画册|Ctrl+Alt+4;幻灯片放映|Ctrl+Alt+5;打印|Ctrl+Alt+6;Web|Ctrl+Alt+7;-;返回上一模块|Ctrl+Alt+Up;后退|Ctrl+Alt+Left;前进|Ctrl+Alt+Right" }
};
static const MdTab g_tabWps[] = {
    { L"文件", L"新建|Ctrl+N;打开|Ctrl+O;保存|Ctrl+S;另存为|F12;打印|Ctrl+P;关闭|Ctrl+W" },
    { L"开始", L"加粗|Ctrl+B;斜体|Ctrl+I;下划线|Ctrl+U;左对齐|Ctrl+L;居中|Ctrl+E;右对齐|Ctrl+R;格式刷|Ctrl+Shift+C" },
    { L"插入", L"插入超链接|Ctrl+K;插入分页符|Ctrl+Enter;插入脚注|Ctrl+Alt+F" },
    { L"页面布局", L"打开页面设置|Alt+O S" },
    { L"引用", L"插入脚注|Ctrl+Alt+F;插入尾注|Ctrl+Alt+D" },
    { L"审阅", L"拼写检查|F7;新建批注|Ctrl+Alt+M;字数统计|Ctrl+Shift+G" },
    { L"视图", L"全屏|F11;页面视图|Alt+Ctrl+P;大纲视图|Alt+Ctrl+O" }
};
static const MdApp g_mdApps[] = {
    { L"winword", g_tabWord, 10 },
    { L"excel", g_tabExcel, 7 },
    { L"powerpnt", g_tabPpt, 9 },
    { L"photoshop", g_tabPs, 9 },
    { L"lightroom", g_tabLr, 7 },
    { L"wps", g_tabWps, 7 }
};
static const MdTab *g_mmTabs; static int g_mmTabN;   /* the tab set currently on screen */
static const MdApp *MmAppOf(const WCHAR *nm) {
    for (unsigned i = 0; i < sizeof(g_mdApps) / sizeof(g_mdApps[0]); i++) if (!lstrcmpiW(nm, g_mdApps[i].exe)) return &g_mdApps[i];
    return NULL;
}
static void MmTrack(HWND w) {
    DWORD pid = 0, n = MAX_PATH; if (!w) return;
    GetWindowThreadProcessId(w, &pid); if (pid == GetCurrentProcessId()) return;
    WCHAR cls[64] = L""; GetClassNameW(w, cls, 64);
    if (!lstrcmpW(cls, L"Shell_TrayWnd")) return;
    g_mmFg = w; g_mmExe[0] = 0;
    HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (p) { QueryFullProcessImageNameW(p, 0, g_mmExe, &n); CloseHandle(p); }
    lstrcpynW(g_mmName, PathFindFileNameW(g_mmExe), 64); PathRemoveExtensionW(g_mmName);
    g_mmKind = 0;
    if (!lstrcmpiW(g_mmName, L"chrome") || !lstrcmpiW(g_mmName, L"msedge") || !lstrcmpiW(g_mmName, L"firefox") || !lstrcmpiW(g_mmName, L"brave")) g_mmKind = 1;
    else if (!lstrcmpiW(g_mmName, L"explorer")) { g_mmKind = 2; lstrcpyW(g_mmName, !lstrcmpW(cls, L"CabinetWClass") ? L"文件资源管理器" : L"桌面"); }
    if (g_mmName[0] >= L'a' && g_mmName[0] <= L'z') g_mmName[0] -= 32;
}
static void CALLBACK MmHookProc(HWINEVENTHOOK k, DWORD ev, HWND w, LONG o, LONG c, DWORD t, DWORD tm) {
    (void)k; (void)ev; (void)o; (void)c; (void)t; (void)tm;
    HWND old = g_mmFg; MmTrack(w); if (g_mmFg != old && g_sb) PostMessageW(g_sb,WM_MD_SBREDRAW,0,0);
}
static float MmDraw(GpGraphics *g, int H, float x, float xmax, ARGB tc) {
    g_mmN = 0; SetRectEmpty(&g_mmR[0]); for (int i = 1; i < MD_APPMENU_MAX; i++) SetRectEmpty(&g_mmR[i]);
    g_mmTabs = NULL; g_mmTabN = 0;
    if (!cfg.tbApp) { if (g_mmHook) { UnhookWinEvent(g_mmHook); g_mmHook = NULL; } return x; }
    if (!g_mmHook) { g_mmHook = SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, NULL, MmHookProc, 0, 0, WINEVENT_OUTOFCONTEXT); MmTrack(GetForegroundWindow()); }
    static const int gen[] = { 0, 1, 2, 8 }, full[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8 };
    const int *ids = g_mmKind ? full : gen; int n = g_mmKind ? 9 : 4;
    if (cfg.tbAppPlus) { const MdApp *ap = MmAppOf(g_mmName); if (ap) { g_mmTabs = ap->tabs; g_mmTabN = ap->n; ids = NULL; n = ap->n + 1; } }   /* v3.3.1: the app's own ribbon tabs */
    float gap = (float)Sc(cfg.tbGap < 4 ? 4 : cfg.tbGap > 40 ? 40 : cfg.tbGap), cap = (float)Sc(12);   /* the same spacing slider as the custom labels */
    if (cfg.sbStyle == 2 && cfg.sbFloat && gap < (float)Sc(18)) gap = (float)Sc(18);
    for (int k = 0; k < n && g_mmN<MD_APPMENU_MAX; k++) {
        int id;
        const WCHAR *s;
        if (g_mmTabs) {   /* 0 = the app itself, k >= 1 = its ribbon tab (negative id = tab index k - 1) */
            if (k == 0) { id = 0; s = g_mmName[0] ? g_mmName : L"桌面"; }
            else { id = -k; s = g_mmTabs[k - 1].label; }
        } else {
            if (g_mmKind == 2 && (ids[k] == 5 || ids[k] == 6)) continue;   /* Explorer has no history / favourites menu */
            id = ids[k]; s = id ? g_mmTitle[id] : (g_mmName[0] ? g_mmName : L"桌面");
        }
        GpFont *f = ((!id || cfg.tbBold) && g_fDB) ? g_fDB : g_font;   /* the app name is always bold; "bold labels" makes every menu label bold */
        float w = TextWidth(g, s, f) + 2;
        if (x + w > xmax - cap) break;
        DrawTextBox(g, s, f, x, 0, w, (float)H, tc, TRUE);
        g_mmId[g_mmN] = id; SetRect(&g_mmR[g_mmN++], (int)x - Sc(7), 0, (int)(x + w) + Sc(7), H);
        x += w + gap;
    }
    return x;
}
/* "text|shortcut", ";" separates items, "-" is a separator, "@x" opens a shell folder */
static const WCHAR *MmSpec(int id) {
    BOOL b = g_mmKind == 1, e = g_mmKind == 2;
    switch (id) {
    case 1: return b ? L"新建标签页|Ctrl+T;新建窗口|Ctrl+N;新建无痕窗口|Ctrl+Shift+N;恢复关闭的标签页|Ctrl+Shift+T;-;打开文件…|Ctrl+O;打开位置…|Ctrl+L;-;关闭窗口|Ctrl+Shift+W;关闭标签页|Ctrl+W;将网页存储为…|Ctrl+S;-;打印…|Ctrl+P"
                 : e ? L"新建窗口|Ctrl+N;新建标签页|Ctrl+T;新建文件夹|Ctrl+Shift+N;-;打开…|Enter;关闭窗口|Ctrl+W;-;显示简介|Alt+Enter;-;移到回收站|Delete"
                     : L"新建窗口|Ctrl+N;打开…|Ctrl+O;-;关闭窗口|Ctrl+W;存储|Ctrl+S;-;打印…|Ctrl+P";
    case 2: return e ? L"撤销|Ctrl+Z;重做|Ctrl+Y;-;剪切|Ctrl+X;复制|Ctrl+C;粘贴|Ctrl+V;全选|Ctrl+A;-;重命名|F2;删除|Delete;-;属性|Alt+Enter;搜索|Ctrl+F"
                     : L"撤销|Ctrl+Z;重做|Ctrl+Y;-;剪切|Ctrl+X;复制|Ctrl+C;粘贴|Ctrl+V;全选|Ctrl+A;-;搜索|Ctrl+F";
    case 3: return b ? L"始终显示书签栏|Ctrl+Shift+B;-;停止|Esc;重新载入此页|Ctrl+R;强制重新载入|Ctrl+Shift+R;-;进入全屏幕|F11;实际大小|Ctrl+0;放大|Ctrl+=;缩小|Ctrl+-;-;开发者工具|Ctrl+Shift+I;查看源代码|Ctrl+U"
                     : L"刷新|F5;进入全屏幕|F11";
    case 4: return b ? L"返回|Alt+Left;前进|Alt+Right"
                     : L"返回|Alt+Left;前进|Alt+Right;上层文件夹|Alt+Up;-;前往文件夹…|Ctrl+L;-;最近|@Recent;文稿|@Personal;桌面|@Desktop;下载|@Downloads;个人|@Profile;此电脑|@MyComputerFolder;应用程序|@AppsFolder";
    case 5: return b ? L"主页|Alt+Home;返回|Alt+Left;前进|Alt+Right;-;显示完整历史记录|Ctrl+H;清除浏览数据…|Ctrl+Shift+Delete" : L"返回|Alt+Left;前进|Alt+Right";
    case 6: return b ? L"书签管理器|Ctrl+Shift+O;-;为此页添加书签…|Ctrl+D;为所有标签页添加书签…|Ctrl+Shift+D" : L"固定到快速访问请在文件夹上右键|";
    case 7: return L"新建标签页|Ctrl+T;关闭标签页|Ctrl+W;恢复标签|Ctrl+Shift+T;-;下一个标签页|Ctrl+Tab;上一个标签页|Ctrl+Shift+Tab";
    }
    return L"";
}
static void MmKeys(const WCHAR *s) {
    static const struct { const WCHAR *n; WORD v; } K[] = { {L"Ctrl",VK_CONTROL}, {L"Shift",VK_SHIFT}, {L"Alt",VK_MENU}, {L"Enter",VK_RETURN}, {L"Delete",VK_DELETE}, {L"Esc",VK_ESCAPE}, {L"Tab",VK_TAB},
        {L"Left",VK_LEFT}, {L"Right",VK_RIGHT}, {L"Up",VK_UP}, {L"Down",VK_DOWN}, {L"Home",VK_HOME}, {L"Space",VK_SPACE}, {L"F1",VK_F1}, {L"F2",VK_F2}, {L"F4",VK_F4}, {L"F5",VK_F5}, {L"F7",VK_F7}, {L"F9",VK_F9}, {L"F11",VK_F11}, {L"F12",VK_F12}, {L"=",VK_OEM_PLUS}, {L"-",VK_OEM_MINUS} };
    WORD v[4]; int n = 0; WCHAR buf[28]; lstrcpynW(buf, s, 28);
    for (WCHAR *t = buf; *t && n < 4; ) {
        WCHAR *q = wcschr(t + 1, L'+'); if (q) *q = 0;
        WORD k = 0; for (unsigned i = 0; i < sizeof(K) / sizeof(K[0]); i++) if (!lstrcmpW(t, K[i].n)) k = K[i].v;
        if (!k && !t[1]) k = (WORD)(VkKeyScanW(t[0]) & 0xFF);
        if (k) v[n++] = k;
        if (!q) break;
        t = q + 1;
    }
    INPUT in[8]; memset(in, 0, sizeof(in));
    for (int i = 0; i < n; i++) {
        WORD a = v[i], b = v[n - 1 - i];
        DWORD xa = (a >= VK_PRIOR && a <= VK_DOWN) || a == VK_DELETE ? KEYEVENTF_EXTENDEDKEY : 0, xb = (b >= VK_PRIOR && b <= VK_DOWN) || b == VK_DELETE ? KEYEVENTF_EXTENDEDKEY : 0;
        in[i].type = INPUT_KEYBOARD; in[i].ki.wVk = a; in[i].ki.dwFlags = xa;
        in[n + i].type = INPUT_KEYBOARD; in[n + i].ki.wVk = b; in[n + i].ki.dwFlags = xb | KEYEVENTF_KEYUP;
    }
    SendInput(n * 2, in, sizeof(INPUT));
}
static BOOL MmClick(HWND h, POINT p) {
    int i = 0; while (i < g_mmN && !PtInRect(&g_mmR[i], p)) i++;
    if (i >= g_mmN) return FALSE;
    int id = g_mmId[i], n = 0; HWND tgt = g_mmFg;
    typedef struct { CmItem m[112]; WCHAR act[112][28]; WCHAR spec[4096]; } Scratch;
    Scratch *buf=(Scratch*)HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,sizeof(Scratch));
    if(!buf)return TRUE;
    CmItem *m=buf->m; WCHAR (*act)[28]=buf->act;   /* v3.3.1: 一个功能区选项卡的全部命令都要放得下 */
    const WCHAR *sp = id < 0 ? ((g_mmTabs && -id - 1 < g_mmTabN) ? g_mmTabs[-id - 1].spec : NULL) : (id ? MmSpec(id) : NULL);   /* v3.3.1: a tab of the app's own ribbon */
    if (id == 0) {   /* about the app: name, version, size */
        WCHAR line[72]; DWORD z = 0, sz = GetFileVersionInfoSizeW(g_mmExe, &z); WIN32_FILE_ATTRIBUTE_DATA fa;
        n = CmAdd(m, n, 0, g_mmName, CM_HDR);
        void *d = sz ? HeapAlloc(GetProcessHeap(), 0, sz) : NULL; VS_FIXEDFILEINFO *vi; UINT vl;
        if (d && GetFileVersionInfoW(g_mmExe, 0, sz, d) && VerQueryValueW(d, L"\\", (void**)&vi, &vl)) { wsprintfW(line, L"版本 %d.%d.%d", HIWORD(vi->dwFileVersionMS), LOWORD(vi->dwFileVersionMS), HIWORD(vi->dwFileVersionLS)); n = CmAdd(m, n, 0, line, CM_DIS); }
        if (d) HeapFree(GetProcessHeap(), 0, d);
        if (GetFileAttributesExW(g_mmExe, GetFileExInfoStandard, &fa)) { wsprintfW(line, L"程序大小 %u KB", (unsigned)(fa.nFileSizeLow / 1024)); n = CmAdd(m, n, 0, line, CM_DIS); }
    } else if (id == 8) {
        n = CmAdd(m, n, 101, L"最小化", 0); n = CmAdd(m, n, 102, L"缩放", 0); n = CmAdd(m, n, 0, L"", CM_SEP); n = CmAdd(m, n, 103, L"关闭窗口", 0);
    } else if (sp && sp[0]) {
        WCHAR *spec=buf->spec; lstrcpynW(spec,sp,4096);
        for (WCHAR *t = spec; t && *t && n < 112; ) {
            WCHAR *q = wcschr(t, L';'); if (q) *q = 0;
            WCHAR *a = wcschr(t, L'|'); if (a) *a++ = 0;
            if (!lstrcmpW(t, L"-")) n = CmAdd(m, n, 0, L"", CM_SEP);
            else { int at = n; n = CmAdd(m, n, at + 1, t, a && *a ? 0 : CM_DIS); if (a) { lstrcpynW(act[at], a, 28); if (*a != L'@') lstrcpynW(m[at].hint, a, 28); } }
            t = q ? q + 1 : NULL;
        }
    }
    POINT o = { g_mmR[i].left, 0 }; ClientToScreen(h, &o);
    { RECT bw; GetWindowRect(h, &bw); o.y = bw.bottom + Sc(6) - 8 - SHM; o.x -= 0; }   /* the menu always opens BELOW the bar with a visible gap (it used to flip above and cover it) */
    int r; { BOOL sl=g_menuLeft, old=gMenuOpen; int se=g_menuEdge;gMenuOpen=TRUE;g_menuLeft=TRUE;g_menuEdge=E_TOP;
        r=ShowMenu(m,n,o.x+SHM,o.y);g_menuLeft=sl;g_menuEdge=se;gMenuOpen=old; }
    WCHAR selected[28]=L""; if(r>0&&r<=112)lstrcpynW(selected,act[r-1],28);
    HeapFree(GetProcessHeap(),0,buf);
    if(r<=0)return TRUE;
    if (r <= 112 && selected[0] == L'@') { WCHAR arg[48]; wsprintfW(arg, L"shell:%s", selected + 1); ShellExecuteW(NULL, L"open", L"explorer.exe", arg, NULL, SW_SHOWNORMAL); return TRUE; }
    if (!IsWindow(tgt)) return TRUE;
    if (r == 101) ShowWindow(tgt, SW_MINIMIZE);
    else if (r == 102) ShowWindow(tgt, IsZoomed(tgt) ? SW_RESTORE : SW_MAXIMIZE);
    else if (r == 103) PostMessageW(tgt, WM_CLOSE, 0, 0);
    else if (r <= 112) { SetForegroundWindow(tgt); Sleep(40); if (GetForegroundWindow() == tgt) MmKeys(selected); }
    return TRUE;
}
