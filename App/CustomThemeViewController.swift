import UIKit
import PhotosUI
import UniformTypeIdentifiers

/// Unified Wallpaper Market (synced from GitHub `topangag/Ninebot_4.3/nbtheme-replicas`)
/// and streamlined Custom Wallpaper importer (Photos / local `.nbtheme` + optional boot animation).
final class CustomThemeViewController: UIViewController, UIDocumentPickerDelegate, PHPickerViewControllerDelegate, UICollectionViewDataSource, UICollectionViewDelegate {
    private let marketStore = WallpaperMarketStore.shared
    private var marketItems: [WallpaperMarketItem] = []
    private var marketStatusNote = "正在同步 GitHub 壁纸仓库…"
    private var activeTaskItemID: String?
    private var itemProgress: [String: Float] = [:]
    private var itemFeedback: [String: (text: String, isError: Bool)] = [:]

    // Target dashboard host (defaults to Direct 192.168.169.1; supports custom IP in top-right menu)
    private static let savedHostKey = "CustomThemeTargetHost"
    private static let savedCustomIPKey = "CustomThemeCustomIP"
    private var targetHost: String = {
        let saved = UserDefaults.standard.string(forKey: "CustomThemeTargetHost")?.trimmingCharacters(in: .whitespacesAndNewlines) ?? ""
        if !saved.isEmpty, saved != InstrumentRoute.softAP {
            return saved
        }
        return InstrumentRoute.direct
    }()

    // Mode & Slot controls
    private let modeControl = UISegmentedControl(items: ["壁纸市场", "自定义导入"])
    private let slotPicker = UISegmentedControl(items: ["当前槽", "槽 A", "槽 B", "槽 C"])

    // Market tab UI
    private let marketContainer = UIView()
    private let marketBannerLabel = UILabel()
    private var collectionView: UICollectionView!
    private let refreshControl = UIRefreshControl()

    // Custom import tab UI
    private let customScroll = UIScrollView()
    private var themeName = "未选择壁纸"
    private var activeRfs: Data?
    private var lastJpeg: Data?
    private var importedArchive: Data?
    private var revision = 0
    private var bootFrames: [Data] = []
    private var bootFps: CustomThemeEngine.BootAnimFps = .fps15
    private var pickingVideoForBoot = false

    private let previewView = UIImageView()
    private let emptyPreviewHint = UILabel()
    private let nameLabel = UILabel()
    private let bootBadgeLabel = UILabel()
    private let statusLabel = UILabel()
    private let progressBar = UIProgressView(progressViewStyle: .default)
    private let bootFpsSeg = UISegmentedControl(items: ["15 FPS", "20 FPS", "24 FPS", "30 FPS"])
    private let clearBootButton = UIButton(type: .system)
    private let pushButton = UIButton(type: .system)
    private let exportButton = UIButton(type: .system)

    override func viewDidLoad() {
        super.viewDidLoad()
        overrideUserInterfaceStyle = .dark
        title = "壁纸市场"
        view.backgroundColor = .black
        navigationItem.largeTitleDisplayMode = .never

        setupNavigationItems()
        setupTopControls()
        setupMarketView()
        setupCustomImportView()
        switchMode()

        marketItems = marketStore.cachedCatalogOrFallback()
        collectionView.reloadData()
        refreshMarketCatalog()
    }

    // MARK: - Navigation & Top Controls

    private func setupNavigationItems() {
        let refreshItem = UIBarButtonItem(
            image: UIImage(systemName: "arrow.clockwise"),
            style: .plain,
            target: self,
            action: #selector(refreshMarketCatalog)
        )
        let moreItem = UIBarButtonItem(
            image: UIImage(systemName: "ellipsis.circle"),
            menu: buildMoreMenu()
        )
        navigationItem.rightBarButtonItems = [moreItem, refreshItem]
    }

    private func buildMoreMenu() -> UIMenu {
        let isCustomHost = targetHost != InstrumentRoute.direct
        let direct = UIAction(
            title: "Direct (192.168.169.1)",
            image: UIImage(systemName: "dot.radiowaves.left.and.right"),
            state: !isCustomHost ? .on : .off
        ) { [weak self] _ in
            self?.applyTargetHost(InstrumentRoute.direct)
        }
        let customIP = UIAction(
            title: isCustomHost ? "自定义 IP (\(targetHost))" : "自定义 IP 地址",
            image: UIImage(systemName: "network"),
            state: isCustomHost ? .on : .off
        ) { [weak self] _ in
            self?.promptCustomHost()
        }
        let hostMenu = UIMenu(title: "仪表推送地址", options: .displayInline, children: [direct, customIP])

        let clearCache = UIAction(
            title: "清除壁纸缓存",
            image: UIImage(systemName: "trash")
        ) { [weak self] _ in
            self?.marketStore.clearCache()
            self?.itemFeedback.removeAll()
            self?.collectionView.reloadData()
            self?.refreshMarketCatalog()
        }

        let resetDefault = UIAction(
            title: "恢复仪表默认主题",
            image: UIImage(systemName: "arrow.counterclockwise"),
            attributes: .destructive
        ) { [weak self] _ in
            self?.confirmResetDevice()
        }

        return UIMenu(children: [hostMenu, clearCache, resetDefault])
    }

    private func applyTargetHost(_ host: String) {
        targetHost = host
        UserDefaults.standard.set(host, forKey: Self.savedHostKey)
        if host != InstrumentRoute.direct {
            UserDefaults.standard.set(host, forKey: Self.savedCustomIPKey)
        }
        setupNavigationItems()
        let modeNote = host == InstrumentRoute.direct ? "Direct (\(host))" : "自定义 IP (\(host))"
        marketBannerLabel.text = "当前推送地址：\(modeNote)"
        if activeRfs != nil {
            statusLabel.text = "当前推送地址：\(modeNote)"
        }
    }

    private func promptCustomHost() {
        let alert = UIAlertController(
            title: "自定义仪表 IP 地址",
            message: "输入仪表局域网 IPv4 地址（默认 Direct 模式为 192.168.169.1）",
            preferredStyle: .alert
        )
        let prefill: String
        if targetHost != InstrumentRoute.direct {
            prefill = targetHost
        } else {
            prefill = UserDefaults.standard.string(forKey: Self.savedCustomIPKey) ?? ""
        }
        alert.addTextField { tf in
            tf.placeholder = "例如 192.168.169.1"
            tf.text = prefill
            tf.keyboardType = .numbersAndPunctuation
            tf.autocorrectionType = .no
            tf.autocapitalizationType = .none
            tf.clearButtonMode = .whileEditing
        }
        alert.addAction(UIAlertAction(title: "取消", style: .cancel))
        alert.addAction(UIAlertAction(title: "确定", style: .default) { [weak self] _ in
            guard let self else { return }
            let raw = alert.textFields?.first?.text?.trimmingCharacters(in: .whitespacesAndNewlines) ?? ""
            guard self.isValidIPv4(raw) else {
                let err = UIAlertController(
                    title: "IP 地址格式无效",
                    message: "请输入正确的 IPv4 地址，例如 192.168.169.1。",
                    preferredStyle: .alert
                )
                err.addAction(UIAlertAction(title: "重新输入", style: .default) { [weak self] _ in
                    self?.promptCustomHost()
                })
                err.addAction(UIAlertAction(title: "取消", style: .cancel))
                self.present(err, animated: true)
                return
            }
            self.applyTargetHost(raw)
        })
        present(alert, animated: true)
    }

    private func isValidIPv4(_ value: String) -> Bool {
        let parts = value.split(separator: ".", omittingEmptySubsequences: false)
        guard parts.count == 4 else { return false }
        for part in parts {
            guard !part.isEmpty, part.count <= 3, part.allSatisfy({ $0.isASCII && $0.isNumber }),
                  let num = Int(part), (0...255).contains(num) else {
                return false
            }
        }
        return true
    }

    private func setupTopControls() {
        modeControl.selectedSegmentIndex = 0
        modeControl.addTarget(self, action: #selector(switchMode), for: .valueChanged)
        modeControl.translatesAutoresizingMaskIntoConstraints = false

        let slotTitle = UILabel()
        slotTitle.text = "目标槽位"
        slotTitle.font = .systemFont(ofSize: 13, weight: .medium)
        slotTitle.textColor = .secondaryLabel
        slotTitle.setContentHuggingPriority(.required, for: .horizontal)

        slotPicker.selectedSegmentIndex = 0
        slotPicker.translatesAutoresizingMaskIntoConstraints = false

        let slotRow = UIStackView(arrangedSubviews: [slotTitle, slotPicker])
        slotRow.axis = .horizontal
        slotRow.alignment = .center
        slotRow.spacing = 10
        slotRow.translatesAutoresizingMaskIntoConstraints = false

        let headerStack = UIStackView(arrangedSubviews: [modeControl, slotRow])
        headerStack.axis = .vertical
        headerStack.spacing = 10
        headerStack.translatesAutoresizingMaskIntoConstraints = false
        view.addSubview(headerStack)

        marketContainer.translatesAutoresizingMaskIntoConstraints = false
        customScroll.translatesAutoresizingMaskIntoConstraints = false
        view.addSubview(marketContainer)
        view.addSubview(customScroll)

        NSLayoutConstraint.activate([
            headerStack.topAnchor.constraint(equalTo: view.safeAreaLayoutGuide.topAnchor, constant: 10),
            headerStack.leadingAnchor.constraint(equalTo: view.leadingAnchor, constant: 16),
            headerStack.trailingAnchor.constraint(equalTo: view.trailingAnchor, constant: -16),

            marketContainer.topAnchor.constraint(equalTo: headerStack.bottomAnchor, constant: 10),
            marketContainer.leadingAnchor.constraint(equalTo: view.leadingAnchor),
            marketContainer.trailingAnchor.constraint(equalTo: view.trailingAnchor),
            marketContainer.bottomAnchor.constraint(equalTo: view.bottomAnchor),

            customScroll.topAnchor.constraint(equalTo: headerStack.bottomAnchor, constant: 10),
            customScroll.leadingAnchor.constraint(equalTo: view.leadingAnchor),
            customScroll.trailingAnchor.constraint(equalTo: view.trailingAnchor),
            customScroll.bottomAnchor.constraint(equalTo: view.bottomAnchor)
        ])
    }

    @objc private func switchMode() {
        let isMarket = modeControl.selectedSegmentIndex == 0
        marketContainer.isHidden = !isMarket
        customScroll.isHidden = isMarket
    }

    private var selectedSlot: Int? {
        let idx = slotPicker.selectedSegmentIndex
        return idx == 0 ? nil : idx - 1
    }

    private var selectedSlotName: String {
        slotPicker.titleForSegment(at: slotPicker.selectedSegmentIndex) ?? "当前槽"
    }

    // MARK: - Mode 1: Wallpaper Market

    private func setupMarketView() {
        marketBannerLabel.text = marketStatusNote
        marketBannerLabel.font = .systemFont(ofSize: 12, weight: .medium)
        marketBannerLabel.textColor = .secondaryLabel
        marketBannerLabel.numberOfLines = 1
        marketBannerLabel.translatesAutoresizingMaskIntoConstraints = false
        marketContainer.addSubview(marketBannerLabel)

        let itemSize = NSCollectionLayoutSize(
            widthDimension: .fractionalWidth(0.5),
            heightDimension: .estimated(220)
        )
        let item = NSCollectionLayoutItem(layoutSize: itemSize)
        let groupSize = NSCollectionLayoutSize(
            widthDimension: .fractionalWidth(1.0),
            heightDimension: .estimated(220)
        )
        let group = NSCollectionLayoutGroup.horizontal(layoutSize: groupSize, repeatingSubitem: item, count: 2)
        group.interItemSpacing = .fixed(12)
        let section = NSCollectionLayoutSection(group: group)
        section.interGroupSpacing = 12
        section.contentInsets = NSDirectionalEdgeInsets(top: 6, leading: 14, bottom: 28, trailing: 14)

        collectionView = UICollectionView(frame: .zero, collectionViewLayout: UICollectionViewCompositionalLayout(section: section))
        collectionView.backgroundColor = .black
        collectionView.alwaysBounceVertical = true
        collectionView.dataSource = self
        collectionView.delegate = self
        collectionView.register(WallpaperMarketCell.self, forCellWithReuseIdentifier: WallpaperMarketCell.reuseID)
        collectionView.translatesAutoresizingMaskIntoConstraints = false

        refreshControl.addTarget(self, action: #selector(refreshMarketCatalog), for: .valueChanged)
        collectionView.refreshControl = refreshControl
        marketContainer.addSubview(collectionView)

        NSLayoutConstraint.activate([
            marketBannerLabel.topAnchor.constraint(equalTo: marketContainer.topAnchor, constant: 2),
            marketBannerLabel.leadingAnchor.constraint(equalTo: marketContainer.leadingAnchor, constant: 18),
            marketBannerLabel.trailingAnchor.constraint(equalTo: marketContainer.trailingAnchor, constant: -18),

            collectionView.topAnchor.constraint(equalTo: marketBannerLabel.bottomAnchor, constant: 6),
            collectionView.leadingAnchor.constraint(equalTo: marketContainer.leadingAnchor),
            collectionView.trailingAnchor.constraint(equalTo: marketContainer.trailingAnchor),
            collectionView.bottomAnchor.constraint(equalTo: marketContainer.bottomAnchor)
        ])
    }

    @objc private func refreshMarketCatalog() {
        marketBannerLabel.text = "正在同步 GitHub 壁纸仓库…"
        Task { @MainActor [weak self] in
            guard let self else { return }
            let result = await self.marketStore.fetchCatalog()
            self.marketItems = result.items
            self.marketStatusNote = result.statusNote
            self.marketBannerLabel.text = result.statusNote
            self.refreshControl.endRefreshing()
            self.collectionView.reloadData()
        }
    }

    func collectionView(_ collectionView: UICollectionView, numberOfItemsInSection section: Int) -> Int {
        marketItems.count
    }

    func collectionView(_ collectionView: UICollectionView, cellForItemAt indexPath: IndexPath) -> UICollectionViewCell {
        guard let cell = collectionView.dequeueReusableCell(
            withReuseIdentifier: WallpaperMarketCell.reuseID,
            for: indexPath
        ) as? WallpaperMarketCell else {
            return UICollectionViewCell()
        }
        let item = marketItems[indexPath.item]
        let isCached = marketStore.isPackageCached(item)
        let isBusy = activeTaskItemID == item.id
        let otherBusy = activeTaskItemID != nil && activeTaskItemID != item.id
        let progress = itemProgress[item.id]
        let feedback = itemFeedback[item.id]

        cell.configure(
            item: item,
            isCached: isCached,
            isBusy: isBusy,
            isDisabled: otherBusy,
            progress: progress,
            feedback: feedback
        ) { [weak self] in
            self?.handleMarketItemAction(item)
        }

        cell.representedItemID = item.id
        Task { @MainActor [weak self, weak cell] in
            guard let self else { return }
            let image = await self.marketStore.loadPreviewImage(for: item)
            guard let cell, cell.representedItemID == item.id else { return }
            cell.setPreviewImage(image)
        }
        return cell
    }

    private func handleMarketItemAction(_ item: WallpaperMarketItem) {
        guard activeTaskItemID == nil else { return }
        activeTaskItemID = item.id
        let wasCached = marketStore.isPackageCached(item)
        itemProgress[item.id] = 0.02
        itemFeedback[item.id] = (wasCached ? "正在准备导入到仪表（\(selectedSlotName)）…" : "正在从 GitHub 下载壁纸…", false)
        reloadItem(item.id)

        let host = targetHost
        let slot = selectedSlot
        let slotName = selectedSlotName

        Task { [weak self] in
            guard let self else { return }
            do {
                let raw = try await self.marketStore.downloadPackage(for: item) { pct in
                    DispatchQueue.main.async {
                        self.itemProgress[item.id] = pct * 0.55
                        self.itemFeedback[item.id] = ("正在下载壁纸 \(Int(pct * 100))%…", false)
                        self.reloadItem(item.id)
                    }
                }

                await MainActor.run {
                    self.itemProgress[item.id] = 0.60
                    self.itemFeedback[item.id] = ("下载完成，正在推送到仪表（\(slotName)）…", false)
                    self.reloadItem(item.id)
                }

                let (_, rfs, _) = try CustomThemeEngine.extractFromNbtheme(raw)
                do {
                    let (gen, _) = try await self.pushRfsAsync(host: host, rfsData: rfs, slot: slot) { sent, total in
                        let ratio = Float(sent) / Float(max(1, total))
                        DispatchQueue.main.async {
                            self.itemProgress[item.id] = 0.60 + ratio * 0.40
                            self.reloadItem(item.id)
                        }
                    }
                    await MainActor.run {
                        self.activeTaskItemID = nil
                        self.itemProgress[item.id] = nil
                        self.itemFeedback[item.id] = ("已导入仪表（\(slotName)，第 \(gen) 次加载）", false)
                        self.reloadItem(item.id)
                    }
                } catch {
                    await MainActor.run {
                        self.activeTaskItemID = nil
                        self.itemProgress[item.id] = nil
                        self.itemFeedback[item.id] = ("已下载缓存，连接仪表 Wi-Fi 后点「一键导入」即可推送（\(error.localizedDescription)）", true)
                        self.reloadItem(item.id)
                    }
                }
            } catch {
                await MainActor.run {
                    self.activeTaskItemID = nil
                    self.itemProgress[item.id] = nil
                    self.itemFeedback[item.id] = ("下载失败：\(error.localizedDescription)", true)
                    self.reloadItem(item.id)
                }
            }
        }
    }

    private func reloadItem(_ id: String) {
        if let idx = marketItems.firstIndex(where: { $0.id == id }) {
            let ip = IndexPath(item: idx, section: 0)
            if collectionView.indexPathsForVisibleItems.contains(ip) {
                collectionView.reloadItems(at: [ip])
            } else {
                collectionView.reloadData()
            }
        } else {
            collectionView.reloadData()
        }
    }

    private func pushRfsAsync(
        host: String,
        rfsData: Data,
        slot: Int?,
        onProgress: @escaping @Sendable (Int, Int) -> Void
    ) async throws -> (UInt32, UInt32) {
        try await withCheckedThrowingContinuation { continuation in
            DispatchQueue.global(qos: .userInitiated).async {
                do {
                    let res = try CustomThemeEngine.pushRfs(host: host, rfsData: rfsData, slot: slot, progress: onProgress)
                    continuation.resume(returning: res)
                } catch {
                    continuation.resume(throwing: error)
                }
            }
        }
    }

    // MARK: - Mode 2: Streamlined Custom Import

    private func setupCustomImportView() {
        customScroll.alwaysBounceVertical = true

        let stack = UIStackView()
        stack.axis = .vertical
        stack.spacing = 14
        stack.translatesAutoresizingMaskIntoConstraints = false
        customScroll.addSubview(stack)

        NSLayoutConstraint.activate([
            stack.topAnchor.constraint(equalTo: customScroll.contentLayoutGuide.topAnchor, constant: 8),
            stack.leadingAnchor.constraint(equalTo: customScroll.frameLayoutGuide.leadingAnchor, constant: 16),
            stack.trailingAnchor.constraint(equalTo: customScroll.frameLayoutGuide.trailingAnchor, constant: -16),
            stack.bottomAnchor.constraint(equalTo: customScroll.contentLayoutGuide.bottomAnchor, constant: -28)
        ])

        // Preview card
        previewView.backgroundColor = UIColor(white: 0.10, alpha: 1)
        previewView.contentMode = .scaleAspectFill
        previewView.clipsToBounds = true
        previewView.layer.cornerRadius = 16
        previewView.layer.cornerCurve = .continuous
        previewView.layer.borderWidth = 0.5
        previewView.layer.borderColor = UIColor(white: 1, alpha: 0.12).cgColor
        previewView.heightAnchor.constraint(equalTo: previewView.widthAnchor, multiplier: 272.0 / 480.0).isActive = true

        emptyPreviewHint.text = "从相册选图，或导入本地 .nbtheme 文件"
        emptyPreviewHint.font = .systemFont(ofSize: 14, weight: .medium)
        emptyPreviewHint.textColor = .secondaryLabel
        emptyPreviewHint.textAlignment = .center
        emptyPreviewHint.translatesAutoresizingMaskIntoConstraints = false
        previewView.addSubview(emptyPreviewHint)
        NSLayoutConstraint.activate([
            emptyPreviewHint.centerXAnchor.constraint(equalTo: previewView.centerXAnchor),
            emptyPreviewHint.centerYAnchor.constraint(equalTo: previewView.centerYAnchor),
            emptyPreviewHint.leadingAnchor.constraint(greaterThanOrEqualTo: previewView.leadingAnchor, constant: 16),
            emptyPreviewHint.trailingAnchor.constraint(lessThanOrEqualTo: previewView.trailingAnchor, constant: -16)
        ])

        nameLabel.text = themeName
        nameLabel.font = .systemFont(ofSize: 17, weight: .bold)
        nameLabel.textColor = .white

        statusLabel.text = "支持 480×272 相册图片与 .nbtheme 主题包（上限 2.0 MiB）"
        statusLabel.font = .systemFont(ofSize: 13)
        statusLabel.textColor = .secondaryLabel
        statusLabel.numberOfLines = 0

        progressBar.progress = 0
        progressBar.isHidden = true

        // Two primary source buttons
        let rowPick = UIStackView(arrangedSubviews: [
            makeActionButton("相册选图", icon: "photo.on.rectangle", bg: UIColor(red: 0.11, green: 0.24, blue: 0.38, alpha: 1), action: #selector(pickPhoto)),
            makeActionButton("导入 .nbtheme", icon: "doc.badge.plus", bg: UIColor(white: 0.16, alpha: 1), action: #selector(pickNbtheme))
        ])
        rowPick.axis = .horizontal
        rowPick.distribution = .fillEqually
        rowPick.spacing = 10

        // Optional boot animation card
        let bootCard = UIView()
        bootCard.backgroundColor = UIColor(white: 0.11, alpha: 1)
        bootCard.layer.cornerRadius = 14
        bootCard.layer.cornerCurve = .continuous

        bootBadgeLabel.text = "开机动画：默认内置"
        bootBadgeLabel.font = .systemFont(ofSize: 13, weight: .medium)
        bootBadgeLabel.textColor = UIColor(red: 0.45, green: 0.85, blue: 1.0, alpha: 1)
        bootBadgeLabel.numberOfLines = 0

        let addBootBtn = makeActionButton("附加开机视频", icon: "film", bg: UIColor(white: 0.18, alpha: 1), action: #selector(pickBootVideo))
        clearBootButton.setTitle("清除", for: .normal)
        clearBootButton.setTitleColor(.systemRed, for: .normal)
        clearBootButton.titleLabel?.font = .systemFont(ofSize: 14, weight: .semibold)
        clearBootButton.backgroundColor = UIColor(white: 0.16, alpha: 1)
        clearBootButton.layer.cornerRadius = 10
        clearBootButton.widthAnchor.constraint(equalToConstant: 72).isActive = true
        clearBootButton.heightAnchor.constraint(equalToConstant: 42).isActive = true
        clearBootButton.addTarget(self, action: #selector(clearBootAnim), for: .touchUpInside)
        clearBootButton.isHidden = true

        let bootBtnRow = UIStackView(arrangedSubviews: [addBootBtn, clearBootButton])
        bootBtnRow.axis = .horizontal
        bootBtnRow.spacing = 8

        bootFpsSeg.selectedSegmentIndex = 0
        bootFpsSeg.isHidden = true
        bootFpsSeg.addTarget(self, action: #selector(bootFpsChanged), for: .valueChanged)

        let bootStack = UIStackView(arrangedSubviews: [bootBadgeLabel, bootBtnRow, bootFpsSeg])
        bootStack.axis = .vertical
        bootStack.spacing = 10
        bootStack.translatesAutoresizingMaskIntoConstraints = false
        bootCard.addSubview(bootStack)
        NSLayoutConstraint.activate([
            bootStack.topAnchor.constraint(equalTo: bootCard.topAnchor, constant: 12),
            bootStack.leadingAnchor.constraint(equalTo: bootCard.leadingAnchor, constant: 12),
            bootStack.trailingAnchor.constraint(equalTo: bootCard.trailingAnchor, constant: -12),
            bootStack.bottomAnchor.constraint(equalTo: bootCard.bottomAnchor, constant: -12)
        ])

        pushButton.setTitle("一键推送到仪表", for: .normal)
        pushButton.setTitleColor(.white, for: .normal)
        pushButton.titleLabel?.font = .systemFont(ofSize: 16, weight: .semibold)
        pushButton.backgroundColor = UIColor(red: 0.0, green: 0.52, blue: 0.68, alpha: 1)
        pushButton.layer.cornerRadius = 14
        pushButton.layer.cornerCurve = .continuous
        pushButton.heightAnchor.constraint(equalToConstant: 48).isActive = true
        pushButton.isEnabled = false
        pushButton.alpha = 0.45
        pushButton.addTarget(self, action: #selector(pushToDevice), for: .touchUpInside)

        exportButton.setTitle("导出 .nbtheme 文件", for: .normal)
        exportButton.setTitleColor(.white, for: .normal)
        exportButton.titleLabel?.font = .systemFont(ofSize: 14, weight: .medium)
        exportButton.backgroundColor = UIColor(white: 0.16, alpha: 1)
        exportButton.layer.cornerRadius = 12
        exportButton.heightAnchor.constraint(equalToConstant: 42).isActive = true
        exportButton.addTarget(self, action: #selector(exportNbtheme), for: .touchUpInside)
        exportButton.isHidden = true

        [previewView, nameLabel, statusLabel, progressBar, rowPick, bootCard, pushButton, exportButton].forEach {
            stack.addArrangedSubview($0)
        }
    }

    private func makeActionButton(_ title: String, icon: String, bg: UIColor, action: Selector) -> UIButton {
        var cfg = UIButton.Configuration.filled()
        cfg.title = title
        cfg.image = UIImage(systemName: icon)
        cfg.imagePadding = 6
        cfg.baseBackgroundColor = bg
        cfg.baseForegroundColor = .white
        cfg.cornerStyle = .medium
        let b = UIButton(configuration: cfg)
        b.heightAnchor.constraint(equalToConstant: 44).isActive = true
        b.addTarget(self, action: action, for: .touchUpInside)
        return b
    }

    // MARK: - Custom Import Logic

    private func beginEdit() -> Int {
        revision += 1
        pushButton.isEnabled = false
        pushButton.alpha = 0.45
        exportButton.isEnabled = false
        return revision
    }

    private func finishEdit(_ token: Int) -> Bool {
        guard revision == token else { return false }
        let ready = activeRfs != nil
        pushButton.isEnabled = ready
        pushButton.alpha = ready ? 1.0 : 0.45
        exportButton.isEnabled = ready
        emptyPreviewHint.isHidden = previewView.image != nil
        return true
    }

    private func editError(_ token: Int, _ message: String) {
        DispatchQueue.main.async {
            guard self.finishEdit(token) else { return }
            self.bootFpsSeg.selectedSegmentIndex = Int(self.bootFps.rawValue)
            self.statusLabel.text = message
        }
    }

    private func updateBootControlsVisibility(hasBoot: Bool) {
        clearBootButton.isHidden = !hasBoot
        bootFpsSeg.isHidden = !hasBoot
    }

    @objc private func pickNbtheme() {
        let picker = UIDocumentPickerViewController(forOpeningContentTypes: [UTType.item], asCopy: true)
        picker.delegate = self
        present(picker, animated: true)
    }

    func documentPicker(_ controller: UIDocumentPickerViewController, didPickDocumentsAt urls: [URL]) {
        guard let url = urls.first else { return }
        let token = beginEdit()
        statusLabel.text = "正在解析 .nbtheme 主题包…"
        DispatchQueue.global(qos: .userInitiated).async {
            do {
                guard url.pathExtension.lowercased() == "nbtheme" else {
                    throw CustomThemeEngine.ThemeError.invalidArchive("请选择 .nbtheme 文件。若下载的是 ZIP，请先解压。")
                }
                let size = try url.resourceValues(forKeys: [.fileSizeKey]).fileSize ?? 0
                guard size > 0, size <= CustomThemeEngine.maxNbthemeBytes else {
                    throw CustomThemeEngine.ThemeError.invalidSize("主题文件为空或超过 4 MiB")
                }
                let raw = try Data(contentsOf: url)
                let (name, rfs, prev) = try CustomThemeEngine.extractFromNbtheme(raw)
                let bootInfo = CustomThemeEngine.inspectBootAnimation(in: rfs)
                let wpInfo = CustomThemeEngine.inspectWallpaperProfile(in: rfs)
                var existing: [Data] = []
                if bootInfo.frames > 0, let files = try? CustomThemeEngine.romFiles(rfs) {
                    existing = (0..<bootInfo.frames).compactMap { files[String(format: "boot/%03d.jpg", $0)] }
                    if existing.count != bootInfo.frames { existing = [] }
                }
                let originalFrames = existing
                DispatchQueue.main.async {
                    guard self.finishEdit(token) else { return }
                    self.themeName = name
                    self.activeRfs = rfs
                    self.lastJpeg = nil
                    self.importedArchive = raw
                    self.bootFrames = originalFrames
                    self.bootFps = CustomThemeEngine.BootAnimFps.allCases.first { $0.hz == bootInfo.fps } ?? .fps15
                    self.bootFpsSeg.selectedSegmentIndex = Int(self.bootFps.rawValue)
                    self.nameLabel.text = name
                    self.previewView.image = prev.flatMap { UIImage(data: $0) }
                    self.emptyPreviewHint.isHidden = self.previewView.image != nil
                    let veTag = wpInfo.veReuse ? "局部动画 \(wpInfo.fps) FPS" : (wpInfo.mode >= 2 ? "动态 \(wpInfo.fps) FPS / \(wpInfo.frames) 帧" : "静态壁纸")
                    if bootInfo.frames > 0 {
                        let sec = Double(bootInfo.frames) / Double(max(1, bootInfo.fps))
                        self.bootBadgeLabel.text = String(format: "开机动画：%d 帧 @ %d FPS（%.1f 秒）｜%@", bootInfo.frames, bootInfo.fps, sec, veTag)
                    } else {
                        self.bootBadgeLabel.text = "开机动画：默认内置｜\(veTag)"
                    }
                    self.updateBootControlsVisibility(hasBoot: !originalFrames.isEmpty)
                    self.statusLabel.text = "已就绪：\(name)（\(rfs.count / 1024) KiB / 2048 KiB）"
                    self.pushButton.isEnabled = true
                    self.pushButton.alpha = 1.0
                    self.exportButton.isHidden = false
                }
            } catch {
                self.editError(token, "导入失败：\(error.localizedDescription)")
            }
        }
    }

    @objc private func bootFpsChanged() {
        let fps = CustomThemeEngine.BootAnimFps(rawValue: UInt8(bootFpsSeg.selectedSegmentIndex)) ?? .fps15
        if bootFrames.isEmpty {
            if let rfs = activeRfs, CustomThemeEngine.inspectBootAnimation(in: rfs).frames > 0 {
                bootFpsSeg.selectedSegmentIndex = Int(bootFps.rawValue)
                statusLabel.text = "原始开机帧不完整，请重新选择视频"
                return
            }
            revision += 1
            _ = finishEdit(revision)
            bootFps = fps
            return
        }
        rebuild(bootFrames, fps, beginEdit())
    }

    @objc private func clearBootAnim() {
        rebuild([], bootFps, beginEdit())
    }

    private func rebuild(_ frames: [Data], _ fps: CustomThemeEngine.BootAnimFps, _ token: Int) {
        guard token == revision else { return }
        let archive = importedArchive, jpg = lastJpeg
        DispatchQueue.global(qos: .userInitiated).async {
            do {
                let rfs: Data
                let updated: Data?
                if let archive {
                    (rfs, updated) = try CustomThemeEngine.editingBoot(archive, frames: frames, fps: fps)
                } else if let jpg {
                    rfs = try CustomThemeEngine.compileStaticWallpaperRfs(jpeg480x272: jpg, bootFrames: frames, bootFps: fps)
                    updated = nil
                } else {
                    throw CustomThemeEngine.ThemeError.invalidArchive("请先导入主题或选择壁纸")
                }
                DispatchQueue.main.async {
                    guard self.finishEdit(token) else { return }
                    self.activeRfs = rfs
                    self.importedArchive = updated
                    self.bootFrames = frames
                    self.bootFps = fps
                    self.bootFpsSeg.selectedSegmentIndex = Int(fps.rawValue)
                    self.bootBadgeLabel.text = frames.isEmpty ? "开机动画：默认内置" :
                        String(format: "开机动画：%d 帧 @ %d FPS（%.1f 秒）", frames.count, fps.hz, Double(frames.count) / Double(fps.hz))
                    self.updateBootControlsVisibility(hasBoot: !frames.isEmpty)
                    self.statusLabel.text = "已更新开机动画（\(rfs.count / 1024) KiB / 2048 KiB）"
                    self.pushButton.isEnabled = true
                    self.pushButton.alpha = 1.0
                    self.exportButton.isHidden = false
                }
            } catch {
                self.editError(token, "编辑失败，已保留原主题：\(error.localizedDescription)")
            }
        }
    }

    @objc private func pickBootVideo() {
        guard lastJpeg != nil || importedArchive != nil else {
            statusLabel.text = "请先从相册选图或导入 .nbtheme 文件"
            return
        }
        pickingVideoForBoot = true
        var cfg = PHPickerConfiguration()
        cfg.filter = .videos
        cfg.selectionLimit = 1
        let picker = PHPickerViewController(configuration: cfg)
        picker.delegate = self
        present(picker, animated: true)
    }

    @objc private func pickPhoto() {
        pickingVideoForBoot = false
        var cfg = PHPickerConfiguration()
        cfg.filter = .images
        cfg.selectionLimit = 1
        let picker = PHPickerViewController(configuration: cfg)
        picker.delegate = self
        present(picker, animated: true)
    }

    func picker(_ picker: PHPickerViewController, didFinishPicking results: [PHPickerResult]) {
        picker.dismiss(animated: true)
        guard let provider = results.first?.itemProvider else { return }
        if pickingVideoForBoot {
            guard provider.hasItemConformingToTypeIdentifier(UTType.movie.identifier) else { return }
            let token = beginEdit()
            let fps = bootFps
            statusLabel.text = "正在抽帧并压缩 480×272 开机动画（\(fps.title)）…"
            provider.loadFileRepresentation(forTypeIdentifier: UTType.movie.identifier) { [weak self] url, err in
                guard let self else { return }
                guard let srcUrl = url else {
                    self.editError(token, "读取视频失败：\(err?.localizedDescription ?? "未知错误")")
                    return
                }
                let tmpCopy = FileManager.default.temporaryDirectory.appendingPathComponent("boot_src_\(UUID().uuidString).mov")
                do {
                    try FileManager.default.copyItem(at: srcUrl, to: tmpCopy)
                    defer { try? FileManager.default.removeItem(at: tmpCopy) }
                    let frames = try CustomThemeEngine.prepareBootAnimationFrames(fromVideoURL: tmpCopy, maxFrames: 45, fps: fps)
                    DispatchQueue.main.async {
                        self.rebuild(frames, fps, token)
                    }
                } catch {
                    self.editError(token, "开机动画处理失败：\(error.localizedDescription)")
                }
            }
            return
        }

        guard provider.canLoadObject(ofClass: UIImage.self) else { return }
        let token = beginEdit()
        let frames = importedArchive == nil ? bootFrames : []
        let fps = bootFps
        statusLabel.text = "正在裁剪并编译 480×272 壁纸…"
        provider.loadObject(ofClass: UIImage.self) { [weak self] obj, err in
            guard let self else { return }
            guard let img = obj as? UIImage else {
                self.editError(token, "读取相册图片失败：\(err?.localizedDescription ?? "未知错误")")
                return
            }
            DispatchQueue.global(qos: .userInitiated).async {
                do {
                    let jpg = try CustomThemeEngine.prepareStaticWallpaperJpeg(image: img)
                    let rfs = try CustomThemeEngine.compileStaticWallpaperRfs(jpeg480x272: jpg, bootFrames: frames, bootFps: fps)
                    DispatchQueue.main.async {
                        guard self.finishEdit(token) else { return }
                        self.importedArchive = nil
                        self.bootFrames = frames
                        if frames.isEmpty { self.bootBadgeLabel.text = "开机动画：默认内置" }
                        self.updateBootControlsVisibility(hasBoot: !frames.isEmpty)
                        self.themeName = "相册自定义壁纸"
                        self.lastJpeg = jpg
                        self.activeRfs = rfs
                        self.nameLabel.text = self.themeName
                        self.previewView.image = UIImage(data: jpg)
                        self.emptyPreviewHint.isHidden = true
                        self.statusLabel.text = "已生成 480×272 壁纸（\(rfs.count / 1024) KiB / 2048 KiB）"
                        self.pushButton.isEnabled = true
                        self.pushButton.alpha = 1.0
                        self.exportButton.isHidden = false
                    }
                } catch {
                    self.editError(token, "图片处理失败：\(error.localizedDescription)")
                }
            }
        }
    }

    @objc private func exportNbtheme() {
        guard let rfs = activeRfs else { return }
        do {
            let nb: Data
            if let archive = importedArchive { nb = archive }
            else if let jpg = lastJpeg { nb = try CustomThemeEngine.packNbtheme(name: themeName, jpeg480x272: jpg, rfs: rfs) }
            else { return }
            let tmp = FileManager.default.temporaryDirectory.appendingPathComponent("custom_theme.nbtheme")
            try nb.write(to: tmp)
            let av = UIActivityViewController(activityItems: [tmp], applicationActivities: nil)
            av.popoverPresentationController?.sourceView = exportButton
            av.popoverPresentationController?.sourceRect = exportButton.bounds
            present(av, animated: true)
        } catch {
            statusLabel.text = "导出失败：\(error.localizedDescription)"
        }
    }

    @objc private func pushToDevice() {
        guard let rfs = activeRfs else { return }
        let slot = selectedSlot
        let host = targetHost
        pushButton.isEnabled = false
        pushButton.alpha = 0.6
        progressBar.isHidden = false
        progressBar.progress = 0
        statusLabel.text = "正在推送到仪表（\(selectedSlotName) · \(host)）…"

        DispatchQueue.global(qos: .userInitiated).async {
            do {
                let (gen, _) = try CustomThemeEngine.pushRfs(host: host, rfsData: rfs, slot: slot) { sent, tot in
                    DispatchQueue.main.async {
                        self.progressBar.progress = Float(sent) / Float(max(1, tot))
                    }
                }
                DispatchQueue.main.async {
                    self.statusLabel.text = "已推送到仪表（第 \(gen) 次加载），请核对仪表主页显示。"
                    self.pushButton.isEnabled = true
                    self.pushButton.alpha = 1.0
                    self.progressBar.isHidden = true
                }
            } catch {
                DispatchQueue.main.async {
                    self.statusLabel.text = "推送失败：\(error.localizedDescription)"
                    self.pushButton.isEnabled = true
                    self.pushButton.alpha = 1.0
                    self.progressBar.isHidden = true
                }
            }
        }
    }

    private func confirmResetDevice() {
        let alert = UIAlertController(
            title: "恢复仪表默认主题",
            message: "将重置仪表当前槽位的自定义壁纸，恢复内置默认主题。",
            preferredStyle: .alert
        )
        alert.addAction(UIAlertAction(title: "取消", style: .cancel))
        alert.addAction(UIAlertAction(title: "恢复默认", style: .destructive) { [weak self] _ in
            self?.resetDevice()
        })
        present(alert, animated: true)
    }

    private func resetDevice() {
        let host = targetHost
        marketBannerLabel.text = "正在恢复车机默认主题…"
        statusLabel.text = "正在恢复车机默认主题…"
        DispatchQueue.global(qos: .userInitiated).async {
            do {
                try CustomThemeEngine.resetToDefault(host: host)
                DispatchQueue.main.async {
                    self.marketBannerLabel.text = "车机已恢复内置默认主题"
                    self.statusLabel.text = "车机已恢复内置默认主题"
                }
            } catch {
                DispatchQueue.main.async {
                    self.marketBannerLabel.text = "恢复失败：\(error.localizedDescription)"
                    self.statusLabel.text = "恢复失败：\(error.localizedDescription)"
                }
            }
        }
    }
}

// MARK: - Wallpaper Market Card Cell

private final class WallpaperMarketCell: UICollectionViewCell {
    static let reuseID = "WallpaperMarketCell"
    var representedItemID: String?
    private var onAction: (() -> Void)?

    private let previewImageView = UIImageView()
    private let previewSpinner = UIActivityIndicatorView(style: .medium)
    private let titleLabel = UILabel()
    private let badgeLabel = UILabel()
    private let subtitleLabel = UILabel()
    private let progressBar = UIProgressView(progressViewStyle: .default)
    private let feedbackLabel = UILabel()
    private let actionButton = UIButton(type: .system)

    override init(frame: CGRect) {
        super.init(frame: frame)
        setupCard()
    }

    required init?(coder: NSCoder) { fatalError("init(coder:) has not been implemented") }

    override func prepareForReuse() {
        super.prepareForReuse()
        representedItemID = nil
        previewImageView.image = nil
        previewSpinner.startAnimating()
        progressBar.isHidden = true
        feedbackLabel.isHidden = true
        onAction = nil
    }

    private func setupCard() {
        contentView.backgroundColor = UIColor(white: 0.11, alpha: 1)
        contentView.layer.cornerRadius = 14
        contentView.layer.cornerCurve = .continuous
        contentView.layer.borderWidth = 0.5
        contentView.layer.borderColor = UIColor(white: 1, alpha: 0.10).cgColor
        contentView.clipsToBounds = true

        previewImageView.backgroundColor = UIColor(white: 0.07, alpha: 1)
        previewImageView.contentMode = .scaleAspectFill
        previewImageView.clipsToBounds = true
        previewImageView.translatesAutoresizingMaskIntoConstraints = false
        previewImageView.heightAnchor.constraint(equalTo: previewImageView.widthAnchor, multiplier: 272.0 / 480.0).isActive = true

        previewSpinner.color = .secondaryLabel
        previewSpinner.hidesWhenStopped = true
        previewSpinner.translatesAutoresizingMaskIntoConstraints = false
        previewImageView.addSubview(previewSpinner)

        badgeLabel.font = .systemFont(ofSize: 10, weight: .semibold)
        badgeLabel.textAlignment = .center
        badgeLabel.layer.cornerRadius = 7
        badgeLabel.clipsToBounds = true
        badgeLabel.translatesAutoresizingMaskIntoConstraints = false
        previewImageView.addSubview(badgeLabel)

        NSLayoutConstraint.activate([
            previewSpinner.centerXAnchor.constraint(equalTo: previewImageView.centerXAnchor),
            previewSpinner.centerYAnchor.constraint(equalTo: previewImageView.centerYAnchor),
            badgeLabel.topAnchor.constraint(equalTo: previewImageView.topAnchor, constant: 6),
            badgeLabel.trailingAnchor.constraint(equalTo: previewImageView.trailingAnchor, constant: -6),
            badgeLabel.heightAnchor.constraint(equalToConstant: 18)
        ])

        titleLabel.font = .systemFont(ofSize: 14, weight: .bold)
        titleLabel.textColor = .white
        titleLabel.numberOfLines = 1
        titleLabel.lineBreakMode = .byTruncatingTail

        subtitleLabel.font = .systemFont(ofSize: 11)
        subtitleLabel.textColor = .secondaryLabel
        subtitleLabel.numberOfLines = 2
        subtitleLabel.lineBreakMode = .byTruncatingTail

        progressBar.isHidden = true
        progressBar.tintColor = .systemTeal

        feedbackLabel.font = .systemFont(ofSize: 11, weight: .medium)
        feedbackLabel.numberOfLines = 2
        feedbackLabel.isHidden = true

        actionButton.heightAnchor.constraint(equalToConstant: 34).isActive = true
        actionButton.addTarget(self, action: #selector(tappedAction), for: .touchUpInside)

        let bodyStack = UIStackView(arrangedSubviews: [titleLabel, subtitleLabel, progressBar, feedbackLabel, actionButton])
        bodyStack.axis = .vertical
        bodyStack.spacing = 6
        bodyStack.translatesAutoresizingMaskIntoConstraints = false

        contentView.addSubview(previewImageView)
        contentView.addSubview(bodyStack)

        NSLayoutConstraint.activate([
            previewImageView.topAnchor.constraint(equalTo: contentView.topAnchor),
            previewImageView.leadingAnchor.constraint(equalTo: contentView.leadingAnchor),
            previewImageView.trailingAnchor.constraint(equalTo: contentView.trailingAnchor),

            bodyStack.topAnchor.constraint(equalTo: previewImageView.bottomAnchor, constant: 8),
            bodyStack.leadingAnchor.constraint(equalTo: contentView.leadingAnchor, constant: 10),
            bodyStack.trailingAnchor.constraint(equalTo: contentView.trailingAnchor, constant: -10),
            bodyStack.bottomAnchor.constraint(equalTo: contentView.bottomAnchor, constant: -10)
        ])
    }

    func setPreviewImage(_ image: UIImage?) {
        previewSpinner.stopAnimating()
        previewImageView.image = image
    }

    func configure(
        item: WallpaperMarketItem,
        isCached: Bool,
        isBusy: Bool,
        isDisabled: Bool,
        progress: Float?,
        feedback: (text: String, isError: Bool)?,
        onAction: @escaping () -> Void
    ) {
        self.onAction = onAction
        titleLabel.text = item.title
        subtitleLabel.text = item.subtitle

        if isCached {
            badgeLabel.text = "  已下载  "
            badgeLabel.textColor = UIColor(red: 48/255, green: 209/255, blue: 88/255, alpha: 1)
            badgeLabel.backgroundColor = UIColor(white: 0, alpha: 0.72)
            badgeLabel.isHidden = false
        } else if let size = item.formattedSize {
            badgeLabel.text = "  \(size)  "
            badgeLabel.textColor = UIColor(white: 0.92, alpha: 1)
            badgeLabel.backgroundColor = UIColor(white: 0, alpha: 0.65)
            badgeLabel.isHidden = false
        } else {
            badgeLabel.isHidden = true
        }

        if let progress {
            progressBar.isHidden = false
            progressBar.progress = progress
        } else {
            progressBar.isHidden = true
        }

        if let feedback {
            feedbackLabel.isHidden = false
            feedbackLabel.text = feedback.text
            feedbackLabel.textColor = feedback.isError ? .systemOrange : UIColor(red: 48/255, green: 209/255, blue: 88/255, alpha: 1)
        } else {
            feedbackLabel.isHidden = true
        }

        var cfg = UIButton.Configuration.filled()
        cfg.cornerStyle = .capsule
        cfg.imagePadding = 4
        cfg.contentInsets = NSDirectionalEdgeInsets(top: 4, leading: 8, bottom: 4, trailing: 8)
        let titleAttr: (String) -> AttributedString = { text in
            var attr = AttributedString(text)
            attr.font = .systemFont(ofSize: 12, weight: .semibold)
            return attr
        }
        let imgCfg = UIImage.SymbolConfiguration(pointSize: 11, weight: .semibold)
        if isBusy {
            cfg.attributedTitle = titleAttr("处理中…")
            cfg.showsActivityIndicator = true
            cfg.baseBackgroundColor = UIColor(white: 0.24, alpha: 1)
            cfg.baseForegroundColor = .white
        } else if isCached {
            cfg.attributedTitle = titleAttr("一键导入")
            cfg.image = UIImage(systemName: "arrow.up.circle.fill", withConfiguration: imgCfg)
            cfg.baseBackgroundColor = UIColor(red: 0.0, green: 0.54, blue: 0.68, alpha: 1)
            cfg.baseForegroundColor = .white
        } else {
            cfg.attributedTitle = titleAttr("下载并导入")
            cfg.image = UIImage(systemName: "icloud.and.arrow.down", withConfiguration: imgCfg)
            cfg.baseBackgroundColor = .systemBlue
            cfg.baseForegroundColor = .white
        }
        actionButton.configuration = cfg
        actionButton.isEnabled = !isBusy && !isDisabled
        actionButton.alpha = isDisabled ? 0.5 : 1.0
    }

    @objc private func tappedAction() {
        onAction?()
    }
}
