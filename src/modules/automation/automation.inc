/* ======================= v2.9.4: no-code automation ("Windows functions" for custom tiles / widgets / tabs) =======================
   A custom item with action type 2 holds a list of steps in its target text:   key=parameter >> key=parameter >> ...
   The steps run one after the other on a helper thread (so a "wait" never freezes the dock). The user never types a key:
   the "insert action" menu of the edit dialog writes it (and asks for the parameter in a small box). */
typedef struct { const WCHAR *k, *name, *ask; int cat; } AuAct;
/* cat: 0 power / screen, 1 windows / desktop, 2 sound / media, 3 typing / clipboard, 4 open / run, 5 network / cleaning, 6 conditions (the steps after one only run when it holds), 7 flow / timing */
static const AuAct g_au[] = {
    { L"lock", L"锁定屏幕", NULL, 0 }, { L"sleep", L"睡眠", NULL, 0 }, { L"hibernate", L"休眠", NULL, 0 }, { L"shutdown", L"关机", NULL, 0 }, { L"restart", L"重启", NULL, 0 }, { L"logoff", L"注销", NULL, 0 },
    { L"sdtimer", L"定时关机…", L"多少分钟后关机？", 0 }, { L"sdcancel", L"取消定时关机", NULL, 0 }, { L"monoff", L"关闭显示器", NULL, 0 }, { L"saver", L"启动屏幕保护程序", NULL, 0 },
    { L"keepawake", L"保持唤醒 开 / 关", NULL, 0 }, { L"restartexplorer", L"重启资源管理器（任务栏卡住时）", NULL, 0 },
    { L"desktop", L"显示桌面", NULL, 1 }, { L"minall", L"最小化所有窗口", NULL, 1 }, { L"restoreall", L"还原所有窗口", NULL, 1 }, { L"taskview", L"任务视图（所有窗口 / 虚拟桌面）", NULL, 1 },
    { L"newdesk", L"新建虚拟桌面", NULL, 1 }, { L"deskleft", L"切换到左边的虚拟桌面", NULL, 1 }, { L"deskright", L"切换到右边的虚拟桌面", NULL, 1 }, { L"closedesk", L"关闭当前虚拟桌面", NULL, 1 },
    { L"darkmode", L"切换深色 / 浅色模式", NULL, 1 }, { L"deskicons", L"隐藏 / 显示桌面图标", NULL, 1 }, { L"hiddenfiles", L"显示 / 隐藏 隐藏文件", NULL, 1 }, { L"fileext", L"显示 / 隐藏 文件扩展名", NULL, 1 },
    { L"topmost", L"当前窗口 置顶开关", NULL, 1 }, { L"winalpha", L"当前窗口 设置透明度…", L"不透明度 20–100（100 为恢复）：", 1 },
    { L"minwin", L"当前窗口 最小化", NULL, 1 }, { L"maxwin", L"当前窗口 最大化 / 还原", NULL, 1 }, { L"closewin", L"当前窗口 关闭", NULL, 1 }, { L"fullscreen", L"当前窗口 全屏（F11）", NULL, 1 },
    { L"snapl", L"当前窗口 靠左半屏", NULL, 1 }, { L"snapr", L"当前窗口 靠右半屏", NULL, 1 }, { L"movemon", L"当前窗口 移到另一块显示器", NULL, 1 },
    { L"project", L"投影 / 多显示器模式（Win+P）", NULL, 1 }, { L"screenshot", L"区域截图（Win+Shift+S）", NULL, 1 }, { L"shotfull", L"全屏截图并保存（Win+PrtSc）", NULL, 1 },
    { L"search", L"打开搜索（Win+S）", NULL, 1 }, { L"quick", L"快速设置（Win+A）", NULL, 1 }, { L"notifs", L"通知中心（Win+N）", NULL, 1 }, { L"clipboardhist", L"剪贴板历史（Win+V）", NULL, 1 },
    { L"taskmgr", L"任务管理器", NULL, 1 }, { L"emptybin", L"清空回收站", NULL, 1 },
    { L"mute", L"静音 开 / 关", NULL, 2 }, { L"volup", L"音量调高…", L"调高多少格？（1 格约 2%）", 2 }, { L"voldown", L"音量调低…", L"调低多少格？（1 格约 2%）", 2 }, { L"volset", L"音量设为…", L"音量百分比 0–100：", 2 },
    { L"playpause", L"播放 / 暂停", NULL, 2 }, { L"nexttrack", L"下一首", NULL, 2 }, { L"prevtrack", L"上一首", NULL, 2 },
    { L"type", L"输入文字…（快捷短语）", L"要输入的文字（光标所在的位置）：", 3 }, { L"typedate", L"输入今天的日期（2026-12-09）", NULL, 3 }, { L"typetime", L"输入现在的时间（23:59:59）", NULL, 3 },
    { L"typedatetime", L"输入日期和时间", NULL, 3 }, { L"genpass", L"生成随机密码并复制…", L"密码长度（8–64）：", 3 }, { L"paste", L"粘贴（Ctrl+V）", NULL, 3 }, { L"pastetext", L"粘贴为纯文本", NULL, 3 },
    { L"clip", L"复制文字到剪贴板…", L"要复制的文字：", 3 }, { L"clipclear", L"清空剪贴板", NULL, 3 }, { L"cliptext", L"剪贴板转为纯文本", NULL, 3 }, { L"clipupper", L"剪贴板文字 转大写", NULL, 3 },
    { L"cliplower", L"剪贴板文字 转小写", NULL, 3 }, { L"cliptrim", L"剪贴板文字 去掉首尾空白", NULL, 3 }, { L"clipline", L"剪贴板文字 合并为一行", NULL, 3 },
    { L"hotkey", L"发送快捷键…", L"快捷键，例如 Ctrl+Alt+T、Win+E：", 3 },
    { L"open", L"打开 网址 / 文件 / 程序…", L"网址、文件、文件夹或程序路径：", 4 }, { L"cmd", L"后台运行命令…", L"命令行（不显示窗口）：", 4 }, { L"cmdadmin", L"以管理员身份运行命令…", L"命令行（会弹出管理员确认）：", 4 },
    { L"kill", L"结束进程…", L"进程名，例如 notepad.exe：", 4 }, { L"startup", L"打开“启动应用”管理", NULL, 4 },
    { L"flushdns", L"刷新 DNS 缓存", NULL, 5 }, { L"renewip", L"释放并重新获取 IP", NULL, 5 }, { L"wifioff", L"断开 Wi-Fi", NULL, 5 }, { L"wificonn", L"连接已保存的 Wi-Fi…", L"Wi-Fi 名称：", 5 },
    { L"cleantemp", L"清理临时文件夹", NULL, 5 }, { L"cleanrecent", L"清除最近使用的文件记录", NULL, 5 }, { L"cleanthumb", L"清理图标缓存并重启资源管理器", NULL, 5 },
    { L"onbattery", L"仅当 使用电池时 才继续", NULL, 6 }, { L"onac", L"仅当 接通电源时 才继续", NULL, 6 }, { L"batlow", L"仅当 电量低于…% 才继续", L"电量百分比：", 6 },
    { L"ifrun", L"仅当 某进程在运行 才继续…", L"进程名，例如 chrome.exe：", 6 }, { L"ifnotrun", L"仅当 某进程没运行 才继续…", L"进程名，例如 chrome.exe：", 6 },
    { L"inhours", L"仅当 现在在时间段内 才继续…", L"时间段，例如 09:00-18:00（可跨午夜）：", 6 }, { L"weekday", L"仅当 今天是星期… 才继续", L"星期几（1=周一 … 7=周日），例如 1-5 或 6,7：", 6 },
    { L"ask", L"弹出确认：是否继续…", L"确认窗口里显示的问题：", 6 },
    { L"wait", L"等待…秒", L"等待多少秒？", 7 }, { L"waitmin", L"等待…分钟", L"等待多少分钟？", 7 }, { L"waituntil", L"等到今天 / 明天的某个时刻…", L"时刻，例如 22:30：", 7 },
    { L"notify", L"弹出提醒…", L"提醒内容：", 7 }, { L"remind", L"过一会儿提醒我…", L"分钟数 + 空格 + 内容，例如：25 休息一下：", 7 }, { L"beep", L"播放提示音", NULL, 7 }
};
#define AU_N ((int)(sizeof g_au / sizeof g_au[0]))
static const WCHAR *const g_auCat[] = { L"电源与屏幕", L"窗口与桌面", L"声音与媒体", L"输入与剪贴板", L"打开与运行", L"网络与清理", L"条件（满足才继续）", L"流程与定时" };
typedef struct { const WCHAR *n, *s; } AuPre;
static const AuPre g_auUtil[] = {   /* ready-made steps: nothing to type */
    { L"记事本", L"open=notepad.exe" }, { L"计算器", L"open=calc.exe" }, { L"画图", L"open=mspaint.exe" }, { L"截图工具", L"open=snippingtool.exe" }, { L"写字板", L"open=write.exe" },
    { L"命令提示符", L"open=cmd.exe" }, { L"PowerShell", L"open=powershell.exe" }, { L"远程桌面连接", L"open=mstsc.exe" }, { L"放大镜", L"open=magnify.exe" }, { L"屏幕键盘", L"open=osk.exe" },
    { L"讲述人", L"open=narrator.exe" }, { L"字符映射表", L"open=charmap.exe" }, { L"步骤记录器", L"open=psr.exe" }, { L"系统信息", L"open=msinfo32.exe" }, { L"磁盘清理", L"open=cleanmgr.exe" },
    { L"碎片整理和优化驱动器", L"open=dfrgui.exe" }, { L"Windows 内存诊断", L"open=mdsched.exe" }, { L"DirectX 诊断", L"open=dxdiag.exe" }, { L"系统配置", L"open=msconfig.exe" } };
static const AuPre g_auAdm[] = {
    { L"设备管理器", L"open=devmgmt.msc" }, { L"磁盘管理", L"open=diskmgmt.msc" }, { L"计算机管理", L"open=compmgmt.msc" }, { L"服务", L"open=services.msc" }, { L"事件查看器", L"open=eventvwr.msc" },
    { L"任务计划程序", L"open=taskschd.msc" }, { L"性能监视器", L"open=perfmon.msc" }, { L"资源监视器", L"open=resmon.exe" }, { L"本地组策略", L"open=gpedit.msc" }, { L"本地用户和组", L"open=lusrmgr.msc" },
    { L"共享文件夹", L"open=fsmgmt.msc" }, { L"证书", L"open=certmgr.msc" }, { L"高级安全防火墙", L"open=wf.msc" }, { L"组件服务", L"open=comexp.msc" }, { L"打印管理", L"open=printmanagement.msc" },
    { L"注册表编辑器", L"open=regedit.exe" }, { L"环境变量", L"open=rundll32.exe sysdm.cpl,EditEnvironmentVariables" } };
static const AuPre g_auCpl[] = {
    { L"控制面板", L"open=control.exe" }, { L"网络连接", L"open=ncpa.cpl" }, { L"程序和功能（卸载）", L"open=appwiz.cpl" }, { L"电源选项", L"open=powercfg.cpl" }, { L"声音", L"open=mmsys.cpl" },
    { L"系统属性", L"open=sysdm.cpl" }, { L"鼠标", L"open=main.cpl" }, { L"区域", L"open=intl.cpl" }, { L"日期和时间", L"open=timedate.cpl" }, { L"Windows Defender 防火墙", L"open=firewall.cpl" },
    { L"Internet 选项", L"open=inetcpl.cpl" }, { L"设备和打印机", L"open=control.exe printers" }, { L"用户账户", L"open=control.exe userpasswords2" }, { L"凭据管理器", L"open=control.exe keymgr.dll" } };
static const AuPre g_auFld[] = {
    { L"桌面", L"open=shell:Desktop" }, { L"下载", L"open=shell:Downloads" }, { L"文档", L"open=shell:Personal" }, { L"图片", L"open=shell:My Pictures" }, { L"屏幕截图", L"open=shell:Screenshots" },
    { L"此电脑", L"open=shell:MyComputerFolder" }, { L"回收站", L"open=shell:RecycleBinFolder" }, { L"启动文件夹（当前用户）", L"open=shell:Startup" }, { L"启动文件夹（所有用户）", L"open=shell:Common Startup" },
    { L"AppData", L"open=shell:AppData" }, { L"临时文件夹", L"open=%TEMP%" }, { L"最近使用的文件", L"open=shell:Recent" }, { L"网络位置", L"open=shell:NetworkPlacesFolder" }, { L"所有应用（开始菜单程序）", L"open=shell:Programs" }, { L"“发送到”文件夹", L"open=shell:SendTo" } };
static const AuPre g_auSetA[] = {   /* settings pages: network, devices, system */
    { L"Wi-Fi", L"open=ms-settings:network-wifi" }, { L"以太网", L"open=ms-settings:network-ethernet" }, { L"飞行模式", L"open=ms-settings:network-airplanemode" }, { L"移动热点", L"open=ms-settings:network-mobilehotspot" },
    { L"VPN", L"open=ms-settings:network-vpn" }, { L"代理", L"open=ms-settings:network-proxy" }, { L"蓝牙和设备", L"open=ms-settings:bluetooth" }, { L"打印机和扫描仪", L"open=ms-settings:printers" }, { L"鼠标", L"open=ms-settings:mousetouchpad" },
    { L"USB", L"open=ms-settings:usb" }, { L"自动播放", L"open=ms-settings:autoplay" }, { L"显示", L"open=ms-settings:display" }, { L"夜间模式", L"open=ms-settings:nightlight" }, { L"声音", L"open=ms-settings:sound" },
    { L"通知", L"open=ms-settings:notifications" }, { L"专注助手 / 勿扰", L"open=ms-settings:quietmomentshome" }, { L"电源和电池", L"open=ms-settings:batterysaver" }, { L"存储", L"open=ms-settings:storagesense" },
    { L"多任务处理", L"open=ms-settings:multitasking" }, { L"剪贴板", L"open=ms-settings:clipboard" }, { L"远程桌面", L"open=ms-settings:remotedesktop" }, { L"系统恢复", L"open=ms-settings:recovery" }, { L"激活", L"open=ms-settings:activation" }, { L"关于本机", L"open=ms-settings:about" } };
static const AuPre g_auSetB[] = {   /* settings pages: personalisation, apps, accounts, time, gaming, privacy, update */
    { L"个性化", L"open=ms-settings:personalization" }, { L"壁纸", L"open=ms-settings:personalization-background" }, { L"颜色", L"open=ms-settings:colors" }, { L"主题", L"open=ms-settings:themes" },
    { L"锁屏界面", L"open=ms-settings:lockscreen" }, { L"任务栏", L"open=ms-settings:taskbar" }, { L"字体", L"open=ms-settings:fonts" }, { L"应用和功能", L"open=ms-settings:appsfeatures" }, { L"可选功能", L"open=ms-settings:optionalfeatures" },
    { L"默认应用", L"open=ms-settings:defaultapps" }, { L"启动应用", L"open=ms-settings:startupapps" }, { L"你的信息（账户）", L"open=ms-settings:yourinfo" }, { L"登录选项", L"open=ms-settings:signinoptions" },
    { L"日期和时间", L"open=ms-settings:dateandtime" }, { L"语言和区域", L"open=ms-settings:regionlanguage" }, { L"输入（键盘）", L"open=ms-settings:typing" }, { L"游戏栏", L"open=ms-settings:gaming-gamebar" }, { L"游戏模式", L"open=ms-settings:gaming-gamemode" },
    { L"隐私和安全", L"open=ms-settings:privacy" }, { L"麦克风权限", L"open=ms-settings:privacy-microphone" }, { L"摄像头权限", L"open=ms-settings:privacy-webcam" }, { L"位置权限", L"open=ms-settings:privacy-location" },
    { L"Windows 更新", L"open=ms-settings:windowsupdate" }, { L"Windows 安全中心", L"open=windowsdefender:" } };
static const struct { const WCHAR *t; const AuPre *a; int n; } g_auGrp[] = {
    { L"常用实用程序", g_auUtil, (int)(sizeof g_auUtil / sizeof g_auUtil[0]) }, { L"管理工具", g_auAdm, (int)(sizeof g_auAdm / sizeof g_auAdm[0]) },
    { L"控制面板项", g_auCpl, (int)(sizeof g_auCpl / sizeof g_auCpl[0]) }, { L"常用文件夹", g_auFld, (int)(sizeof g_auFld / sizeof g_auFld[0]) },
    { L"设置页：网络 / 设备 / 系统", g_auSetA, (int)(sizeof g_auSetA / sizeof g_auSetA[0]) }, { L"设置页：个性化 / 应用 / 隐私 / 更新", g_auSetB, (int)(sizeof g_auSetB / sizeof g_auSetB[0]) } };
static const AuPre g_auPow[] = { { L"高性能", L"powerplan=high" }, { L"平衡", L"powerplan=balanced" }, { L"节能", L"powerplan=saver" } };

/* the menu of the dialog button: returns the step text to append, or "" */
static BOOL AuPick(HWND parent, int x, int y, WCHAR *out, int cch) {
    static CmItem top[16], cat[8][28], grp[6][28], cw[4];
    int cn[8] = { 0 }, gn[6] = { 0 }, n = 0, nw = 0;
    for (int i = 0; i < AU_N; i++) cn[g_au[i].cat] = CmAdd(cat[g_au[i].cat], cn[g_au[i].cat], 100 + i, g_au[i].name, 0);
    for (int i = 0; i < 3; i++) nw = CmAdd(cw, nw, 9000 + i, g_auPow[i].n, 0);
    cn[0] = CmAddSub(cat[0], cn[0], L"电源计划", cw, nw);
    for (int k = 0; k < 8; k++) n = CmAddSub(top, n, g_auCat[k], cat[k], cn[k]);
    for (int g = 0; g < 6; g++) { for (int i = 0; i < g_auGrp[g].n; i++) gn[g] = CmAdd(grp[g], gn[g], 1000 + g * 100 + i, g_auGrp[g].a[i].n, 0); n = CmAddSub(top, n, g_auGrp[g].t, grp[g], gn[g]); }
    g_menuEdge = E_TOP;
    int pick = ShowMenu(top, n, x, y);
    g_menuEdge = -1;
    out[0] = 0;
    if (pick >= 100 && pick < 100 + AU_N) {
        const AuAct *a = &g_au[pick - 100]; WCHAR b[200] = L"";
        if (a->ask) {
            if (!InputBox(parent, a->name, a->ask, b, 200, NULL, NULL, 0)) return FALSE;
            StrTrimW(b, L" \t");
            if (!b[0]) return FALSE;
            for (WCHAR *q = b; *q; q++) if (q[0] == L'>' && q[1] == L'>') q[1] = L' ';   /* ">>" is the separator */
            wsprintfW(out, L"%s=%s", a->k, b);
        } else lstrcpynW(out, a->k, cch);
        return TRUE;
    }
    if (pick >= 1000 && pick < 1000 + 6 * 100) { int g = (pick - 1000) / 100, i = (pick - 1000) % 100; if (g < 6 && i < g_auGrp[g].n) { lstrcpynW(out, g_auGrp[g].a[i].s, cch); return TRUE; } }
    if (pick >= 9000 && pick < 9003) { lstrcpynW(out, g_auPow[pick - 9000].s, cch); return TRUE; }
    return FALSE;
}

static BOOL g_auKeep;
static void AuKey(WORD vk, int times) {
    for (int i = 0; i < times; i++) { keybd_event((BYTE)vk, 0, KEYEVENTF_EXTENDEDKEY, 0); keybd_event((BYTE)vk, 0, KEYEVENTF_EXTENDEDKEY | KEYEVENTF_KEYUP, 0); Sleep(15); }
}
static void AuTypeText(const WCHAR *t) {
    Sleep(250);   /* the pop-up / dock gives the focus back to the window behind it */
    for (; *t; t++) {
        INPUT in[2]; ZeroMemory(in, sizeof in);
        in[0].type = in[1].type = INPUT_KEYBOARD;
        if (*t == L'\n') { in[0].ki.wVk = in[1].ki.wVk = VK_RETURN; }
        else { in[0].ki.wScan = in[1].ki.wScan = *t; in[0].ki.dwFlags = KEYEVENTF_UNICODE; in[1].ki.dwFlags = KEYEVENTF_UNICODE | KEYEVENTF_KEYUP; }
        in[1].ki.dwFlags |= KEYEVENTF_KEYUP;
        SendInput(2, in, sizeof(INPUT));
        Sleep(4);
    }
}
static void AuRunHidden(const WCHAR *exe, const WCHAR *args) { ShellExecuteW(NULL, L"open", exe, args, NULL, SW_HIDE); }
static HWND AuFg(void) {   /* the window the user was in: never the dock itself */
    Sleep(180);
    HWND f = GetForegroundWindow(); DWORD pid = 0;
    if (!f) return NULL;
    GetWindowThreadProcessId(f, &pid);
    if (pid == GetCurrentProcessId()) return NULL;
    { WCHAR cn[64]; GetClassNameW(f, cn, 64); if (!lstrcmpW(cn, L"Shell_TrayWnd") || !lstrcmpW(cn, L"Progman") || !lstrcmpW(cn, L"WorkerW")) return NULL; }
    return f;
}
static BOOL AuProcRunning(const WCHAR *name) {
    WCHAR nm[260]; BOOL hit = FALSE;
    lstrcpynW(nm, name, 250); if (!StrStrIW(nm, L".exe")) lstrcatW(nm, L".exe");
    HANDLE sn = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (sn == INVALID_HANDLE_VALUE) return FALSE;
    { PROCESSENTRY32W pe; pe.dwSize = sizeof pe; if (Process32FirstW(sn, &pe)) do { if (!lstrcmpiW(pe.szExeFile, nm)) { hit = TRUE; break; } } while (Process32NextW(sn, &pe)); }
    CloseHandle(sn);
    return hit;
}
static WCHAR *AuClipGet(void) {   /* the clipboard text (heap, caller frees), or NULL */
    WCHAR *r = NULL;
    if (!OpenClipboard(NULL)) return NULL;
    HANDLE h = GetClipboardData(CF_UNICODETEXT);
    if (h) { const WCHAR *t = (const WCHAR *)GlobalLock(h); if (t) { size_t n = lstrlenW(t) + 1; r = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, n * sizeof(WCHAR)); if (r) memcpy(r, t, n * sizeof(WCHAR)); GlobalUnlock(h); } }
    CloseClipboard();
    return r;
}
static void AuClipSet(const WCHAR *p) {
    size_t len = (lstrlenW(p) + 1) * sizeof(WCHAR); HGLOBAL hg = GlobalAlloc(GMEM_MOVEABLE, len);
    if (!hg) return;
    memcpy(GlobalLock(hg), p, len); GlobalUnlock(hg);
    if (OpenClipboard(NULL)) { EmptyClipboard(); if (!SetClipboardData(CF_UNICODETEXT, hg)) GlobalFree(hg); CloseClipboard(); } else GlobalFree(hg);
}
static int AuMin(const WCHAR *t) { int h = 0, m = 0; if (swscanf(t, L"%d:%d", &h, &m) < 1) return -1; return (h % 24) * 60 + m % 60; }
static void AuRegToggle(const WCHAR *name, DWORD a, DWORD b) {   /* Explorer\Advanced value: flips between a and b */
    HKEY hk; DWORD v = 0, sz = 4;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced", 0, KEY_QUERY_VALUE | KEY_SET_VALUE, &hk) != ERROR_SUCCESS) return;
    if (RegQueryValueExW(hk, name, NULL, NULL, (BYTE *)&v, &sz) != ERROR_SUCCESS) v = a;
    v = (v == a) ? b : a;
    RegSetValueExW(hk, name, 0, REG_DWORD, (BYTE *)&v, 4); RegCloseKey(hk);
    SendMessageTimeoutW(HWND_BROADCAST, WM_SETTINGCHANGE, 0, (LPARAM)L"ShellState", SMTO_ABORTIFHUNG, 500, NULL);
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, NULL, NULL);
    { HWND w = FindWindowW(L"Progman", NULL); if (w) PostMessageW(w, WM_KEYDOWN, VK_F5, 0); }
}
static const struct { const WCHAR *k, *combo; } g_auCombo[] = {
    { L"minall", L"Win+M" }, { L"restoreall", L"Win+Shift+M" }, { L"taskview", L"Win+Tab" }, { L"newdesk", L"Ctrl+Win+D" }, { L"deskleft", L"Ctrl+Win+Left" }, { L"deskright", L"Ctrl+Win+Right" },
    { L"closedesk", L"Ctrl+Win+F4" }, { L"fullscreen", L"F11" }, { L"movemon", L"Win+Shift+Left" }, { L"project", L"Win+P" }, { L"shotfull", L"Win+PrintScreen" }, { L"search", L"Win+S" },
    { L"quick", L"Win+A" }, { L"notifs", L"Win+N" }, { L"clipboardhist", L"Win+V" }, { L"paste", L"Ctrl+V" } };
static BOOL AuStep(const WCHAR *k, const WCHAR *p) {   /* FALSE = a condition did not hold: the rest of the steps are skipped */
    int n = _wtoi(p);
    for (int i = 0; i < (int)(sizeof g_auCombo / sizeof g_auCombo[0]); i++) if (!lstrcmpiW(k, g_auCombo[i].k)) { Sleep(220); CcSendCombo(g_auCombo[i].combo); return TRUE; }
    if (!lstrcmpiW(k, L"lock")) DoPowerAction(2);
    else if (!lstrcmpiW(k, L"sleep")) DoPowerAction(3);
    else if (!lstrcmpiW(k, L"hibernate")) AuRunHidden(L"shutdown.exe", L"/h");
    else if (!lstrcmpiW(k, L"shutdown")) DoPowerAction(0);
    else if (!lstrcmpiW(k, L"restart")) DoPowerAction(1);
    else if (!lstrcmpiW(k, L"logoff")) ExitWindowsEx(EWX_LOGOFF, 0);
    else if (!lstrcmpiW(k, L"sdtimer")) { WCHAR a[48]; if (n < 1) n = 1; if (n > 1440) n = 1440; AuRunHidden(L"shutdown.exe", L"/a"); wsprintfW(a, L"/s /t %d", n * 60); AuRunHidden(L"shutdown.exe", a); }
    else if (!lstrcmpiW(k, L"sdcancel")) AuRunHidden(L"shutdown.exe", L"/a");
    else if (!lstrcmpiW(k, L"monoff")) { Sleep(400); SendMessageTimeoutW(HWND_BROADCAST, WM_SYSCOMMAND, SC_MONITORPOWER, 2, SMTO_ABORTIFHUNG, 300, NULL); }
    else if (!lstrcmpiW(k, L"saver")) PostMessageW(GetShellWindow(), WM_SYSCOMMAND, SC_SCREENSAVE, 0);
    else if (!lstrcmpiW(k, L"keepawake")) PostMessageW(g_hwnd, WM_APP_ACT, 2, 0);
    else if (!lstrcmpiW(k, L"restartexplorer")) AuRunHidden(L"cmd.exe", L"/c taskkill /f /im explorer.exe & start explorer.exe");
    else if (!lstrcmpiW(k, L"desktop")) { Sleep(150); CcSendCombo(L"Win+D"); }
    else if (!lstrcmpiW(k, L"darkmode")) {
        DWORD v = 1, sz = 4; HKEY hk;
        if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"AppsUseLightTheme", RRF_RT_REG_DWORD, NULL, &v, &sz) != ERROR_SUCCESS) v = 1;
        v = v ? 0 : 1;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", 0, KEY_SET_VALUE, &hk) == ERROR_SUCCESS) {
            RegSetValueExW(hk, L"AppsUseLightTheme", 0, REG_DWORD, (BYTE *)&v, 4); RegSetValueExW(hk, L"SystemUsesLightTheme", 0, REG_DWORD, (BYTE *)&v, 4); RegCloseKey(hk);
            SendMessageTimeoutW(HWND_BROADCAST, WM_SETTINGCHANGE, 0, (LPARAM)L"ImmersiveColorSet", SMTO_ABORTIFHUNG, 800, NULL);
        }
    }
    else if (!lstrcmpiW(k, L"deskicons")) PostMessageW(g_hwnd, WM_APP_ACT, 1, 0);
    else if (!lstrcmpiW(k, L"hiddenfiles")) AuRegToggle(L"Hidden", 1, 2);
    else if (!lstrcmpiW(k, L"fileext")) AuRegToggle(L"HideFileExt", 0, 1);
    else if (!lstrcmpiW(k, L"topmost")) { HWND f = AuFg(); if (f) SetWindowPos(f, (GetWindowLongW(f, GWL_EXSTYLE) & WS_EX_TOPMOST) ? HWND_NOTOPMOST : HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); }
    else if (!lstrcmpiW(k, L"winalpha")) {
        HWND f = AuFg();
        if (f) { LONG ex = GetWindowLongW(f, GWL_EXSTYLE); if (n < 20) n = 20; if (n >= 100) { SetWindowLongW(f, GWL_EXSTYLE, ex & ~WS_EX_LAYERED); RedrawWindow(f, NULL, NULL, RDW_INVALIDATE | RDW_FRAME | RDW_ALLCHILDREN); } else { SetWindowLongW(f, GWL_EXSTYLE, ex | WS_EX_LAYERED); SetLayeredWindowAttributes(f, 0, (BYTE)(n * 255 / 100), LWA_ALPHA); } }
    }
    else if (!lstrcmpiW(k, L"minwin")) { HWND f = AuFg(); if (f) ShowWindow(f, SW_MINIMIZE); }
    else if (!lstrcmpiW(k, L"maxwin")) { HWND f = AuFg(); if (f) ShowWindow(f, IsZoomed(f) ? SW_RESTORE : SW_MAXIMIZE); }
    else if (!lstrcmpiW(k, L"closewin")) { HWND f = AuFg(); if (f) PostMessageW(f, WM_CLOSE, 0, 0); }
    else if (!lstrcmpiW(k, L"snapl")) { if (AuFg()) CcSendCombo(L"Win+Left"); }
    else if (!lstrcmpiW(k, L"snapr")) { if (AuFg()) CcSendCombo(L"Win+Right"); }
    else if (!lstrcmpiW(k, L"screenshot")) { Sleep(250); CcSendCombo(L"Win+Shift+S"); }
    else if (!lstrcmpiW(k, L"taskmgr")) ShellExecuteW(NULL, L"open", L"taskmgr.exe", NULL, NULL, SW_SHOWNORMAL);
    else if (!lstrcmpiW(k, L"emptybin")) SHEmptyRecycleBinW(NULL, NULL, SHERB_NOCONFIRMATION | SHERB_NOPROGRESSUI | SHERB_NOSOUND);
    else if (!lstrcmpiW(k, L"mute")) AuKey(VK_VOLUME_MUTE, 1);
    else if (!lstrcmpiW(k, L"volup")) AuKey(VK_VOLUME_UP, n < 1 ? 1 : n > 50 ? 50 : n);
    else if (!lstrcmpiW(k, L"voldown")) AuKey(VK_VOLUME_DOWN, n < 1 ? 1 : n > 50 ? 50 : n);
    else if (!lstrcmpiW(k, L"volset")) { if (n < 0) n = 0; if (n > 100) n = 100; AuKey(VK_VOLUME_DOWN, 50); AuKey(VK_VOLUME_UP, n / 2); }
    else if (!lstrcmpiW(k, L"playpause")) AuKey(VK_MEDIA_PLAY_PAUSE, 1);
    else if (!lstrcmpiW(k, L"nexttrack")) AuKey(VK_MEDIA_NEXT_TRACK, 1);
    else if (!lstrcmpiW(k, L"prevtrack")) AuKey(VK_MEDIA_PREV_TRACK, 1);
    else if (!lstrcmpiW(k, L"type")) AuTypeText(p);
    else if (!lstrcmpiW(k, L"typedate") || !lstrcmpiW(k, L"typetime") || !lstrcmpiW(k, L"typedatetime")) {
        SYSTEMTIME st; WCHAR t[48]; GetLocalTime(&st);
        if (!lstrcmpiW(k, L"typedate")) wsprintfW(t, L"%04d-%02d-%02d", st.wYear, st.wMonth, st.wDay);
        else if (!lstrcmpiW(k, L"typetime")) wsprintfW(t, L"%02d:%02d:%02d", st.wHour, st.wMinute, st.wSecond);
        else wsprintfW(t, L"%04d-%02d-%02d %02d:%02d:%02d", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
        AuTypeText(t);
    }
    else if (!lstrcmpiW(k, L"genpass")) {
        static const WCHAR cs[] = L"ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz23456789!@#$%&*-_=+";
        BYTE rnd[64]; WCHAR pw[72]; BOOLEAN (WINAPI *rg)(PVOID, ULONG) = NULL;
        HMODULE ad = LoadLibraryW(L"advapi32.dll"); if (ad) *(FARPROC *)&rg = GetProcAddress(ad, "SystemFunction036");
        if (n < 8) n = 8; if (n > 64) n = 64;
        if (rg && rg(rnd, (ULONG)n)) { for (int i = 0; i < n; i++) pw[i] = cs[rnd[i] % (sizeof cs / sizeof(WCHAR) - 1)]; pw[n] = 0; AuClipSet(pw); SecureZeroMemory(pw, sizeof pw); SecureZeroMemory(rnd, sizeof rnd); }
    }
    else if (!lstrcmpiW(k, L"pastetext")) { WCHAR *t = AuClipGet(); if (t) { AuClipSet(t); HeapFree(GetProcessHeap(), 0, t); } Sleep(250); CcSendCombo(L"Ctrl+V"); }
    else if (!lstrcmpiW(k, L"clip")) AuClipSet(p);
    else if (!lstrcmpiW(k, L"clipclear")) { if (OpenClipboard(NULL)) { EmptyClipboard(); CloseClipboard(); } }
    else if (!lstrcmpiW(k, L"cliptext") || !lstrcmpiW(k, L"clipupper") || !lstrcmpiW(k, L"cliplower") || !lstrcmpiW(k, L"cliptrim") || !lstrcmpiW(k, L"clipline")) {
        WCHAR *t = AuClipGet();
        if (t) {
            if (!lstrcmpiW(k, L"clipupper")) CharUpperW(t);
            else if (!lstrcmpiW(k, L"cliplower")) CharLowerW(t);
            else if (!lstrcmpiW(k, L"cliptrim")) StrTrimW(t, L" \t\r\n");
            else if (!lstrcmpiW(k, L"clipline")) { WCHAR *w = t; for (WCHAR *r = t; *r; r++) { if (*r == L'\r') continue; *w++ = (*r == L'\n') ? L' ' : *r; } *w = 0; StrTrimW(t, L" "); }
            AuClipSet(t); HeapFree(GetProcessHeap(), 0, t);
        }
    }
    else if (!lstrcmpiW(k, L"hotkey")) { Sleep(250); CcSendCombo(p); }
    else if (!lstrcmpiW(k, L"open")) { CcCust t; ZeroMemory(&t, sizeof t); lstrcpynW(t.target, p, 520); CcCustOpen(&t); }
    else if (!lstrcmpiW(k, L"cmd")) { WCHAR a[600]; wsprintfW(a, L"/c %s", p); AuRunHidden(L"cmd.exe", a); }
    else if (!lstrcmpiW(k, L"cmdadmin")) { WCHAR a[600]; wsprintfW(a, L"/c %s", p); ShellExecuteW(NULL, L"runas", L"cmd.exe", a, NULL, SW_HIDE); }
    else if (!lstrcmpiW(k, L"kill")) { WCHAR a[300]; wsprintfW(a, L"/f /im \"%s%s\"", p, StrStrIW(p, L".exe") ? L"" : L".exe"); AuRunHidden(L"taskkill.exe", a); }
    else if (!lstrcmpiW(k, L"startup")) ShellExecuteW(NULL, L"open", L"ms-settings:startupapps", NULL, NULL, SW_SHOWNORMAL);
    else if (!lstrcmpiW(k, L"powerplan")) AuRunHidden(L"powercfg.exe", !lstrcmpiW(p, L"high") ? L"/setactive SCHEME_MIN" : !lstrcmpiW(p, L"saver") ? L"/setactive SCHEME_MAX" : L"/setactive SCHEME_BALANCED");
    else if (!lstrcmpiW(k, L"flushdns")) AuRunHidden(L"ipconfig.exe", L"/flushdns");
    else if (!lstrcmpiW(k, L"renewip")) AuRunHidden(L"cmd.exe", L"/c ipconfig /release & ipconfig /renew");
    else if (!lstrcmpiW(k, L"wifioff")) AuRunHidden(L"netsh.exe", L"wlan disconnect");
    else if (!lstrcmpiW(k, L"wificonn")) { WCHAR a[300]; wsprintfW(a, L"wlan connect name=\"%s\"", p); AuRunHidden(L"netsh.exe", a); }
    else if (!lstrcmpiW(k, L"cleantemp")) AuRunHidden(L"cmd.exe", L"/c del /f /s /q \"%TEMP%\\*\" >nul 2>&1 & for /d %d in (\"%TEMP%\\*\") do rd /s /q \"%d\" >nul 2>&1");
    else if (!lstrcmpiW(k, L"cleanrecent")) AuRunHidden(L"cmd.exe", L"/c del /f /q \"%APPDATA%\\Microsoft\\Windows\\Recent\\*.lnk\" >nul 2>&1");
    else if (!lstrcmpiW(k, L"cleanthumb")) AuRunHidden(L"cmd.exe", L"/c taskkill /f /im explorer.exe & del /a /q \"%LOCALAPPDATA%\\Microsoft\\Windows\\Explorer\\iconcache*\" \"%LOCALAPPDATA%\\Microsoft\\Windows\\Explorer\\thumbcache*\" >nul 2>&1 & start explorer.exe");
    else if (!lstrcmpiW(k, L"onbattery") || !lstrcmpiW(k, L"onac") || !lstrcmpiW(k, L"batlow")) {
        SYSTEM_POWER_STATUS ps; if (!GetSystemPowerStatus(&ps)) return TRUE;
        if (!lstrcmpiW(k, L"onbattery")) return ps.ACLineStatus == 0;
        if (!lstrcmpiW(k, L"onac")) return ps.ACLineStatus == 1;
        return ps.BatteryLifePercent != 255 && ps.BatteryLifePercent < n;
    }
    else if (!lstrcmpiW(k, L"ifrun")) return AuProcRunning(p);
    else if (!lstrcmpiW(k, L"ifnotrun")) return !AuProcRunning(p);
    else if (!lstrcmpiW(k, L"inhours")) {
        WCHAR b[40]; lstrcpynW(b, p, 40); WCHAR *d = StrChrW(b, L'-'); if (!d) return TRUE; *d++ = 0;
        int a0 = AuMin(b), b0 = AuMin(d); SYSTEMTIME st; GetLocalTime(&st); int now = st.wHour * 60 + st.wMinute;
        if (a0 < 0 || b0 < 0) return TRUE;
        return a0 <= b0 ? (now >= a0 && now < b0) : (now >= a0 || now < b0);
    }
    else if (!lstrcmpiW(k, L"weekday")) {
        SYSTEMTIME st; GetLocalTime(&st); int wd = st.wDayOfWeek == 0 ? 7 : st.wDayOfWeek; BOOL ok = FALSE;
        for (const WCHAR *q = p; *q; ) {
            if (*q >= L'1' && *q <= L'7') {
                int a0 = *q - L'0', b0 = a0; q++;
                if (*q == L'-' && q[1] >= L'1' && q[1] <= L'7') { b0 = q[1] - L'0'; q += 2; }
                if (wd >= a0 && wd <= b0) ok = TRUE;
            } else q++;
        }
        return ok;
    }
    else if (!lstrcmpiW(k, L"ask")) return MessageBoxW(NULL, p, L"MiniDock 自动化", MB_YESNO | MB_ICONQUESTION | MB_TOPMOST | MB_SETFOREGROUND) == IDYES;
    else if (!lstrcmpiW(k, L"wait")) { if (n < 1) n = 1; if (n > 3600) n = 3600; Sleep((DWORD)n * 1000); }
    else if (!lstrcmpiW(k, L"waitmin")) { if (n < 1) n = 1; if (n > 1440) n = 1440; Sleep((DWORD)n * 60000); }
    else if (!lstrcmpiW(k, L"waituntil")) {
        int t0 = AuMin(p); SYSTEMTIME st; GetLocalTime(&st);
        if (t0 >= 0) { int now = st.wHour * 60 + st.wMinute, d = t0 - now; if (d <= 0) d += 1440; Sleep((DWORD)(d * 60 - st.wSecond) * 1000); }
    }
    else if (!lstrcmpiW(k, L"notify")) { WCHAR *c = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, 400 * sizeof(WCHAR)); if (c) { lstrcpynW(c, p, 400); if (!PostMessageW(g_hwnd, WM_APP_ACT, 3, (LPARAM)c)) HeapFree(GetProcessHeap(), 0, c); } }
    else if (!lstrcmpiW(k, L"remind")) {
        int mins = _wtoi(p); const WCHAR *msg = p; while (*msg && *msg != L' ') msg++; while (*msg == L' ') msg++;
        if (mins < 1) mins = 1; if (mins > 1440) mins = 1440;
        Sleep((DWORD)mins * 60000);
        WCHAR *c = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, 400 * sizeof(WCHAR));
        if (c) { lstrcpynW(c, *msg ? msg : L"时间到了", 400); if (!PostMessageW(g_hwnd, WM_APP_ACT, 3, (LPARAM)c)) HeapFree(GetProcessHeap(), 0, c); }
        MessageBeep(MB_ICONASTERISK);
    }
    else if (!lstrcmpiW(k, L"beep")) MessageBeep(MB_ICONASTERISK);
    return TRUE;
}
static volatile LONG g_auBusy;
static DWORD WINAPI AuThread(LPVOID pv) {
    WCHAR *s = (WCHAR *)pv; HRESULT hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    for (WCHAR *q = s; q && *q; ) {
        WCHAR *e = wcsstr(q, L">>"); if (e) *e = 0;
        WCHAR *eq = StrChrW(q, L'='), emp[2] = { 0 }, *p = emp;
        if (eq) { *eq = 0; p = eq + 1; }
        StrTrimW(q, L" \t"); StrTrimW(p, L" \t");
        if (*q && !AuStep(q, p)) break;   /* a condition that does not hold ends the run */
        q = e ? e + 2 : NULL;
    }
    if (hr == S_OK || hr == S_FALSE) CoUninitialize();
    HeapFree(GetProcessHeap(), 0, s);
    InterlockedDecrement(&g_auBusy);
    return 0;
}
static void AutoRunAsync(const WCHAR *spec) {
    if (!spec || !spec[0] || g_auBusy >= 6) return;
    WCHAR *s = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, 560 * sizeof(WCHAR));
    if (!s) return;
    lstrcpynW(s, spec, 560);
    InterlockedIncrement(&g_auBusy);
    HANDLE th = CreateThread(NULL, 0, AuThread, s, 0, NULL);
    if (th) CloseHandle(th); else { InterlockedDecrement(&g_auBusy); HeapFree(GetProcessHeap(), 0, s); }
}
