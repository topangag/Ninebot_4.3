import Foundation
import UIKit

/// GitHub-backed wallpaper market service for `topangag/Ninebot_4.3` (`nbtheme-replicas/`).
/// Fetches the live directory tree from GitHub with local disk caching so downloaded themes
/// can be one-tap imported even while offline on the Ninebot dashboard Wi-Fi.
struct WallpaperMarketItem: Codable, Hashable, Identifiable {
    let id: String
    let title: String
    let subtitle: String
    let nbthemePath: String
    let previewPath: String?
    let sizeBytes: Int?

    var nbthemeFileName: String {
        (nbthemePath as NSString).lastPathComponent
    }

    var formattedSize: String? {
        guard let bytes = sizeBytes, bytes > 0 else { return nil }
        if bytes >= 1024 * 1024 {
            return String(format: "%.1f MB", Double(bytes) / (1024.0 * 1024.0))
        }
        return "\(max(1, bytes / 1024)) KB"
    }
}

final class WallpaperMarketStore {
    static let shared = WallpaperMarketStore()

    static let repoBaseURL = "https://github.com/topangag/Ninebot_4.3"
    static let repoBranch = "main"
    static let wallpaperFolder = "nbtheme-replicas"

    private struct KnownMeta {
        let title: String
        let subtitle: String
        let sortOrder: Int
    }

    private static let knownMetadata: [String: KnownMeta] = [
        "eva_system01": KnownMeta(
            title: "EVA 战术蜂窝",
            subtitle: "蜂窝底纹、扫描线大车速、档位六边形、输出功率柱与动态 SYNC 示波器",
            sortOrder: 1
        ),
        "ktm_track_big": KnownMeta(
            title: "KTM 赛道 · 大数字",
            subtitle: "斜杠零巨型车速、全宽反色功率尺带（0–4 kW）与档位阶梯",
            sortOrder: 2
        ),
        "bmw_id8": KnownMeta(
            title: "BMW iDrive 8",
            subtitle: "左右箭形车速与 ePower 仪表随档位变色，三角网格与能量回收箭头",
            sortOrder: 3
        ),
        "miui_ui": KnownMeta(
            title: "米系 UI",
            subtitle: "两侧随车速滚动刻度带、瞬时功率滑条与按档位变色底部光晕",
            sortOrder: 4
        ),
        "cp2077_breach": KnownMeta(
            title: "赛博朋克 2077 · 骇入",
            subtitle: "BREACH 骇入协议矩阵、霓虹描边巨型车速与星形档位徽章",
            sortOrder: 5
        ),
        "audi_mib": KnownMeta(
            title: "MIB 数字座舱",
            subtitle: "运动风折线功率轨道、斜体车速居中、电量环与 POWER/REGEN 双圆环",
            sortOrder: 6
        ),
        "polestar_design": KnownMeta(
            title: "极星仪表",
            subtitle: "三列极简布局、悬浮深色分割线、激活橙色状态与星形开机动画",
            sortOrder: 7
        ),
        "star_voyage_8bit": KnownMeta(
            title: "星际航行 · 8BIT",
            subtitle: "原创 8-bit 像素星空、档位阶梯与曲率飞行开机动画",
            sortOrder: 8
        )
    ]

    static let fallbackItems: [WallpaperMarketItem] = [
        WallpaperMarketItem(
            id: "eva_system01",
            title: "EVA 战术蜂窝",
            subtitle: "蜂窝底纹、扫描线大车速、档位六边形、输出功率柱与动态 SYNC 示波器",
            nbthemePath: "nbtheme-replicas/eva_system01/eva_system01_43.nbtheme",
            previewPath: "nbtheme-replicas/eva_system01/preview_2.png",
            sizeBytes: 1_894_822
        ),
        WallpaperMarketItem(
            id: "ktm_track_big",
            title: "KTM 赛道 · 大数字",
            subtitle: "斜杠零巨型车速、全宽反色功率尺带（0–4 kW）与档位阶梯",
            nbthemePath: "nbtheme-replicas/ktm_track_big/ktm_track_big_43.nbtheme",
            previewPath: "nbtheme-replicas/ktm_track_big/preview_2.png",
            sizeBytes: 1_468_352
        ),
        WallpaperMarketItem(
            id: "bmw_id8",
            title: "BMW iDrive 8",
            subtitle: "左右箭形车速与 ePower 仪表随档位变色，三角网格与能量回收箭头",
            nbthemePath: "nbtheme-replicas/bmw_id8/bmw_id8_43.nbtheme",
            previewPath: "nbtheme-replicas/bmw_id8/preview_2.png",
            sizeBytes: 2_014_421
        ),
        WallpaperMarketItem(
            id: "miui_ui",
            title: "米系 UI",
            subtitle: "两侧随车速滚动刻度带、瞬时功率滑条与按档位变色底部光晕",
            nbthemePath: "nbtheme-replicas/miui_ui/miui_ui_43.nbtheme",
            previewPath: "nbtheme-replicas/miui_ui/preview_2.png",
            sizeBytes: 1_162_389
        ),
        WallpaperMarketItem(
            id: "cp2077_breach",
            title: "赛博朋克 2077 · 骇入",
            subtitle: "BREACH 骇入协议矩阵、霓虹描边巨型车速与星形档位徽章",
            nbthemePath: "nbtheme-replicas/cp2077_breach/cp2077_breach_43.nbtheme",
            previewPath: "nbtheme-replicas/cp2077_breach/preview_2.png",
            sizeBytes: 1_855_391
        ),
        WallpaperMarketItem(
            id: "audi_mib",
            title: "MIB 数字座舱",
            subtitle: "运动风折线功率轨道、斜体车速居中、电量环与 POWER/REGEN 双圆环",
            nbthemePath: "nbtheme-replicas/audi_mib/audi_mib_43.nbtheme",
            previewPath: "nbtheme-replicas/audi_mib/preview_2.png",
            sizeBytes: 1_240_197
        ),
        WallpaperMarketItem(
            id: "polestar_design",
            title: "极星仪表",
            subtitle: "三列极简布局、悬浮深色分割线、激活橙色状态与星形开机动画",
            nbthemePath: "nbtheme-replicas/polestar_design/polestar_design_43.nbtheme",
            previewPath: "nbtheme-replicas/polestar_design/preview_2.png",
            sizeBytes: 612_710
        ),
        WallpaperMarketItem(
            id: "star_voyage_8bit",
            title: "星际航行 · 8BIT",
            subtitle: "原创 8-bit 像素星空、档位阶梯与曲率飞行开机动画",
            nbthemePath: "nbtheme-replicas/star_voyage_8bit/star_voyage_8bit_43.nbtheme",
            previewPath: "nbtheme-replicas/star_voyage_8bit/preview_2.png",
            sizeBytes: 2_932_459
        )
    ]

    private let imageCache = NSCache<NSString, UIImage>()
    private let session: URLSession
    private let cacheRootURL: URL
    private let previewsDirURL: URL
    private let packagesDirURL: URL
    private let catalogCacheURL: URL

    private init() {
        let cfg = URLSessionConfiguration.default
        cfg.timeoutIntervalForRequest = 15
        cfg.timeoutIntervalForResource = 45
        cfg.requestCachePolicy = .reloadIgnoringLocalCacheData
        self.session = URLSession(configuration: cfg)

        let caches = FileManager.default.urls(for: .cachesDirectory, in: .userDomainMask).first
            ?? FileManager.default.temporaryDirectory
        self.cacheRootURL = caches.appendingPathComponent("WallpaperMarket", isDirectory: true)
        self.previewsDirURL = cacheRootURL.appendingPathComponent("previews", isDirectory: true)
        self.packagesDirURL = cacheRootURL.appendingPathComponent("packages", isDirectory: true)
        self.catalogCacheURL = cacheRootURL.appendingPathComponent("catalog.json")
        try? FileManager.default.createDirectory(at: previewsDirURL, withIntermediateDirectories: true)
        try? FileManager.default.createDirectory(at: packagesDirURL, withIntermediateDirectories: true)
    }

    // MARK: - URLs

    private func encodedRepoPath(_ repoPath: String) -> String {
        repoPath
            .split(separator: "/")
            .map { seg in
                String(seg).addingPercentEncoding(withAllowedCharacters: .urlPathAllowed) ?? String(seg)
            }
            .joined(separator: "/")
    }

    private func rawDownloadURL(forRepoPath repoPath: String) -> URL? {
        let encoded = encodedRepoPath(repoPath)
        return URL(string: "\(Self.repoBaseURL)/raw/\(Self.repoBranch)/\(encoded)")
    }

    private func treeAPIURL() -> URL? {
        var comps = URLComponents()
        comps.scheme = "https"
        comps.host = "api.github.com"
        comps.path = "/repos/topangag/Ninebot_4.3/git/trees/\(Self.repoBranch)"
        comps.queryItems = [URLQueryItem(name: "recursive", value: "1")]
        return comps.url
    }

    // MARK: - Local Cache Helpers

    func cachedPackageURL(for item: WallpaperMarketItem) -> URL {
        let safeName = "\(item.id)__\(item.nbthemeFileName)".replacingOccurrences(of: "/", with: "_")
        return packagesDirURL.appendingPathComponent(safeName)
    }

    func isPackageCached(_ item: WallpaperMarketItem) -> Bool {
        let url = cachedPackageURL(for: item)
        guard let attrs = try? FileManager.default.attributesOfItem(atPath: url.path),
              let size = attrs[.size] as? Int else { return false }
        return size > 0 && size <= CustomThemeEngine.maxNbthemeBytes
    }

    func cachedCatalogOrFallback() -> [WallpaperMarketItem] {
        if let data = try? Data(contentsOf: catalogCacheURL),
           let items = try? JSONDecoder().decode([WallpaperMarketItem].self, from: data),
           !items.isEmpty {
            return items
        }
        return Self.fallbackItems
    }

    func clearCache() {
        imageCache.removeAllObjects()
        try? FileManager.default.removeItem(at: previewsDirURL)
        try? FileManager.default.removeItem(at: packagesDirURL)
        try? FileManager.default.removeItem(at: catalogCacheURL)
        try? FileManager.default.createDirectory(at: previewsDirURL, withIntermediateDirectories: true)
        try? FileManager.default.createDirectory(at: packagesDirURL, withIntermediateDirectories: true)
    }

    // MARK: - GitHub Catalog Sync

    private struct GitTreeResponse: Decodable {
        struct Entry: Decodable {
            let path: String
            let type: String
            let size: Int?
        }
        let tree: [Entry]
    }

    func fetchCatalog() async -> (items: [WallpaperMarketItem], fromRemote: Bool, statusNote: String) {
        if let url = treeAPIURL() {
            var req = URLRequest(url: url)
            req.setValue("application/vnd.github+json", forHTTPHeaderField: "Accept")
            req.setValue("Ninebot_4.3-iOS", forHTTPHeaderField: "User-Agent")
            req.timeoutInterval = 12

            if let (data, resp) = try? await session.data(for: req),
               let http = resp as? HTTPURLResponse,
               (200..<300).contains(http.statusCode),
               let parsed = try? JSONDecoder().decode(GitTreeResponse.self, from: data) {
                let items = Self.buildCatalog(from: parsed.tree)
                if !items.isEmpty {
                    if let encoded = try? JSONEncoder().encode(items) {
                        try? encoded.write(to: catalogCacheURL, options: .atomic)
                    }
                    return (items, true, "已同步 GitHub 仓库 · 共 \(items.count) 款壁纸")
                }
            }
        }

        let local = cachedCatalogOrFallback()
        return (local, false, "离线模式（显示缓存/内置目录，共 \(local.count) 款）")
    }

    private static func buildCatalog(from entries: [GitTreeResponse.Entry]) -> [WallpaperMarketItem] {
        let prefix = wallpaperFolder + "/"
        var grouped: [String: [GitTreeResponse.Entry]] = [:]
        for entry in entries where entry.type == "blob" && entry.path.hasPrefix(prefix) {
            let rel = String(entry.path.dropFirst(prefix.count))
            let parts = rel.split(separator: "/")
            guard parts.count >= 2 else { continue }
            let folder = String(parts[0])
            grouped[folder, default: []].append(entry)
        }

        var items: [WallpaperMarketItem] = []
        for (folder, files) in grouped {
            let nbFiles = files.filter { $0.path.lowercased().hasSuffix(".nbtheme") }
            guard let nbEntry = nbFiles.first(where: { $0.path.lowercased().contains("_43.nbtheme") }) ?? nbFiles.first else {
                continue
            }

            let imageExts = [".png", ".jpg", ".jpeg", ".webp"]
            let imageFiles = files.filter { entry in
                let lower = entry.path.lowercased()
                return imageExts.contains { lower.hasSuffix($0) }
            }
            let previewEntry = imageFiles.first(where: { ($0.path as NSString).lastPathComponent.lowercased() == "preview_2.png" })
                ?? imageFiles.first(where: { ($0.path as NSString).lastPathComponent.lowercased().hasPrefix("preview") })
                ?? imageFiles.first

            let meta = knownMetadata[folder]
            let displayName = meta?.title ?? folder
                .replacingOccurrences(of: "_", with: " ")
                .replacingOccurrences(of: "-", with: " ")
                .capitalized
            let subtitle = meta?.subtitle ?? "GitHub 仓库壁纸 · \((nbEntry.path as NSString).lastPathComponent)"

            items.append(WallpaperMarketItem(
                id: folder,
                title: displayName,
                subtitle: subtitle,
                nbthemePath: nbEntry.path,
                previewPath: previewEntry?.path,
                sizeBytes: nbEntry.size
            ))
        }

        return items.sorted { lhs, rhs in
            let lOrder = knownMetadata[lhs.id]?.sortOrder ?? 999
            let rOrder = knownMetadata[rhs.id]?.sortOrder ?? 999
            if lOrder != rOrder { return lOrder < rOrder }
            return lhs.title.localizedCaseInsensitiveCompare(rhs.title) == .orderedAscending
        }
    }

    // MARK: - Preview Image Loader

    func loadPreviewImage(for item: WallpaperMarketItem) async -> UIImage? {
        let key = item.id as NSString
        if let cached = imageCache.object(forKey: key) {
            return cached
        }
        let diskURL = previewsDirURL.appendingPathComponent("\(item.id).img")
        if let data = try? Data(contentsOf: diskURL), let img = UIImage(data: data) {
            imageCache.setObject(img, forKey: key)
            return img
        }
        guard let previewPath = item.previewPath,
              let url = rawDownloadURL(forRepoPath: previewPath) else { return nil }
        var req = URLRequest(url: url)
        req.timeoutInterval = 15
        if let (data, resp) = try? await session.data(for: req),
           let http = resp as? HTTPURLResponse,
           (200..<300).contains(http.statusCode),
           let img = UIImage(data: data) {
            try? data.write(to: diskURL, options: .atomic)
            imageCache.setObject(img, forKey: key)
            return img
        }
        return nil
    }

    // MARK: - .nbtheme Downloader

    func downloadPackage(
        for item: WallpaperMarketItem,
        forceRefresh: Bool = false,
        progress: @escaping @Sendable (Float) -> Void
    ) async throws -> Data {
        let diskURL = cachedPackageURL(for: item)
        if !forceRefresh,
           let cached = try? Data(contentsOf: diskURL),
           !cached.isEmpty,
           cached.count <= CustomThemeEngine.maxNbthemeBytes {
            progress(1.0)
            return cached
        }

        guard let url = rawDownloadURL(forRepoPath: item.nbthemePath) else {
            throw CustomThemeEngine.ThemeError.network("无效的壁纸下载地址")
        }

        var req = URLRequest(url: url)
        req.timeoutInterval = 30
        let (asyncBytes, resp) = try await session.bytes(for: req)
        guard let http = resp as? HTTPURLResponse, (200..<300).contains(http.statusCode) else {
            let code = (resp as? HTTPURLResponse)?.statusCode ?? -1
            throw CustomThemeEngine.ThemeError.network("下载失败 (HTTP \(code))")
        }

        let expected = resp.expectedContentLength > 0
            ? Int(resp.expectedContentLength)
            : (item.sizeBytes ?? 0)
        var buffer = Data()
        if expected > 0 { buffer.reserveCapacity(min(expected, CustomThemeEngine.maxNbthemeBytes)) }

        var lastReportCount = 0
        for try await byte in asyncBytes {
            buffer.append(byte)
            if buffer.count > CustomThemeEngine.maxNbthemeBytes {
                throw CustomThemeEngine.ThemeError.invalidSize("壁纸文件超过 4 MiB 上限")
            }
            if expected > 0 && buffer.count - lastReportCount >= 32_768 {
                lastReportCount = buffer.count
                progress(min(0.99, Float(buffer.count) / Float(expected)))
            }
        }

        guard !buffer.isEmpty else {
            throw CustomThemeEngine.ThemeError.invalidArchive("下载的壁纸文件为空")
        }
        try? buffer.write(to: diskURL, options: .atomic)
        progress(1.0)
        return buffer
    }
}
