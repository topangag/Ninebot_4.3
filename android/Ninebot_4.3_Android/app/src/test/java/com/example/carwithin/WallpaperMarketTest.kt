package com.example.carwithin

import org.junit.*
import java.io.File
import org.json.JSONArray

class WallpaperMarketTest {
    @Test fun catalogPreference() {
        val tree="""{"tree":[
            {"type":"blob","path":"nbtheme-replicas/a/old.nbtheme"},
            {"type":"blob","path":"nbtheme-replicas/a/new_43.nbtheme","size":123,"sha":"0123456789012345678901234567890123456789"},
            {"type":"blob","path":"nbtheme-replicas/a/x.jpg"},
            {"type":"blob","path":"nbtheme-replicas/a/preview_2.png"},
            {"type":"blob","path":"other/b/test.nbtheme"}]}"""
        val item=MarketCatalog.parse(tree,emptyList()).single()
        check(item.preview!!.endsWith("preview_2.png") && item.path.endsWith("new_43.nbtheme"))
        check(runCatching { MarketCatalog.validate(item,ByteArray(123)) }.isFailure)
    }

    @Test fun staticRoundTrip() {
        val jpg=byteArrayOf(-1,-40,-1,-39)
        val rfs=CustomThemeEngine.compileStaticWallpaperRfs(jpg)
        val archive=CustomThemeEngine.packNbtheme("wallpaper",jpg,rfs)
        val (added,next)=BootEditor.edit(archive,listOf(jpg),2)
        check(BootEditor.count(added)==1 && BootEditor.tier(added)==2)
        check(BootEditor.edit(next,emptyList(),0).first.contentEquals(rfs))
        check(runCatching { BootEditor.edit(archive,List(61){jpg},0) }.isFailure)
        check(runCatching { BootEditor.edit(archive,listOf(ByteArray(28673)),0) }.isFailure)
    }

    @Test fun liveCatalogFixtures() {
        val dir=System.getenv("N3_MARKET_SAMPLES")
        Assume.assumeTrue(dir!=null && File(dir).isDirectory)
        val list=JSONArray(File("src/main/assets/market/catalog.json").readText())
        check(list.length()==8)
        repeat(list.length()) { index ->
            val meta=list.getJSONObject(index)
            val item=Wallpaper(meta.getString("id"),"","",meta.getInt("size"),meta.getString("sha"))
            val data=File(dir,item.path.substringAfterLast('/')).readBytes()
            val rfs=MarketCatalog.validate(item,data)
            val (changed,zip)=BootEditor.edit(data,null,3)
            check(BootEditor.tier(changed)==3 && BootEditor.count(changed)==BootEditor.count(rfs))
            val cleared=BootEditor.edit(zip,emptyList(),0).first
            val assets=BootEditor.files(cleared)
            check(BootEditor.count(cleared)==0 && assets.keys.none { it.startsWith("boot/") })
            check(BootEditor.files(rfs).filterKeys { !it.startsWith("boot/") }.all { (k,v)->v.contentEquals(assets[k]) })
            println("PASS "+item.id)
        }
    }
}
