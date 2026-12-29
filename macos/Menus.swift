import AppKit

/// Keep native AppKit commands, shortcuts, responders and the system Apple menu intact.
@MainActor final class MenuLanguage: NSObject {
    private let titles: [[String]] = [
        ["文件", "檔案", "File", "ファイル"],
        ["编辑", "編輯", "Edit", "編集"],
        ["显示", "顯示方式", "View", "表示"],
        ["窗口", "視窗", "Window", "ウインドウ"],
        ["帮助", "輔助說明", "Help", "ヘルプ"],
        ["设置…", "設定…", "Settings…", "設定…"],
        ["服务", "服務", "Services", "サービス"],
        ["隐藏其他", "隱藏其他", "Hide Others", "ほかを隠す"],
        ["全部显示", "全部顯示", "Show All", "すべてを表示"],
        ["关闭窗口", "關閉視窗", "Close Window", "ウインドウを閉じる"],
        ["关闭", "關閉", "Close", "閉じる"],
        ["撤销", "還原", "Undo", "取り消す"],
        ["重做", "重做", "Redo", "やり直す"],
        ["剪切", "剪下", "Cut", "カット"],
        ["拷贝", "拷貝", "Copy", "コピー"],
        ["粘贴", "貼上", "Paste", "ペースト"],
        ["粘贴并匹配样式", "貼上並符合樣式", "Paste and Match Style", "ペーストしてスタイルを合わせる"],
        ["删除", "刪除", "Delete", "削除"],
        ["全选", "全選", "Select All", "すべてを選択"],
        ["查找", "尋找", "Find", "検索"],
        ["替换", "替代", "Substitutions", "自動置換"],
        ["听写", "聽寫", "Dictation", "音声入力"],
        ["表情与符号", "表情符號與其他符號", "Emoji & Symbols", "絵文字と記号"],
        ["进入全屏幕", "進入全螢幕", "Enter Full Screen", "フルスクリーンにする"],
        ["退出全屏幕", "結束全螢幕", "Exit Full Screen", "フルスクリーンを解除"],
        ["最小化", "縮到最小", "Minimize", "しまう"],
        ["缩放", "縮放", "Zoom", "拡大／縮小"],
        ["前置全部窗口", "將所有視窗移至最前面", "Bring All to Front", "すべてを手前に移動"],
        ["关于 Giftia 工具箱", "關於 Giftia 工具箱", "About Giftia Toolbox", "Giftia ツールボックスについて"],
        ["隐藏 Giftia 工具箱", "隱藏 Giftia 工具箱", "Hide Giftia Toolbox", "Giftia ツールボックスを隠す"],
        ["退出 Giftia 工具箱", "結束 Giftia 工具箱", "Quit Giftia Toolbox", "Giftia ツールボックスを終了"],
        ["Giftia 工具箱帮助", "Giftia 工具箱輔助說明", "Giftia Toolbox Help", "Giftia ツールボックスヘルプ"]
    ]
    private var updating = false
    private var pending = false
    func start() {
        let center = NotificationCenter.default
        for name in [NSMenu.didAddItemNotification, NSMenu.didChangeItemNotification,
                     NSApplication.didBecomeActiveNotification] {
            center.addObserver(self, selector: #selector(refreshSoon), name: name, object: nil)
        }
        refreshSoon()
    }
    @objc func refreshSoon() {
        guard !updating && !pending else { return }
        pending = true
        DispatchQueue.main.async { [weak self] in
            self?.pending = false
            self?.refresh()
        }
    }
    func refresh() {
        guard let main = NSApp.mainMenu, !updating else { return }
        updating = true
        defer { updating = false }
        let code = UserDefaults.standard.string(forKey: "interfaceLanguage") ?? "zh-Hans"
        let i = AppLanguage.codes.firstIndex(of: code) ?? 0
        func apply(_ item: NSMenuItem) {
            guard !item.isSeparatorItem else { return }
            let name = item.title
            var translated = titles.first { $0.contains(name) }?[i]
            if let action = item.action {
                switch NSStringFromSelector(action) {
                case "orderFrontStandardAboutPanel:": translated = titles[27][i]
                case "hide:": translated = titles[28][i]
                case "terminate:": translated = titles[29][i]
                case "showSettingsWindow:": translated = titles[5][i]
                default: break
                }
            }
            guard let translated else { return }
            if name != translated { item.title = translated }
            if let child = item.submenu, child.title != translated { child.title = translated }
        }
        for (idx, root) in main.items.enumerated() {
            if idx > 0 { apply(root) }
            for entry in root.submenu?.items ?? [] {
                // Leave user documents and the dynamically populated window list alone.
                if entry.target is NSWindow { continue }
                apply(entry)
            }
        }
    }
}
