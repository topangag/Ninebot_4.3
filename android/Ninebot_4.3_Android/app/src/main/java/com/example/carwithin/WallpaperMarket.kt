package com.example.carwithin

import android.content.Context
import android.graphics.BitmapFactory
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.asImageBitmap
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import kotlinx.coroutines.*
import org.json.*
import java.io.*
import java.net.*
import java.security.MessageDigest

internal data class Wallpaper(val id:String,val title:String,val description:String,val size:Int,
    val sha:String,val path:String="nbtheme-replicas/$id/"+id+"_43.nbtheme",val preview:String?=null)

internal object MarketCatalog {
    fun parse(data:String, defaults:List<Wallpaper>):List<Wallpaper> {
        val root=JSONObject(data)
        require(!root.optBoolean("truncated"))
        val tree=root.getJSONArray("tree")
        val files=(0 until tree.length()).map { tree.getJSONObject(it) }.filter {
            val path=it.getString("path")
            it.optString("type")=="blob" && path.startsWith("nbtheme-replicas/") &&
                path.split('/').let { parts -> parts.size>=3 && parts.none { part -> part in listOf("",".","..") } }
        }.groupBy { it.getString("path").split('/')[1] }
        val order=defaults.map { it.id }
        return files.mapNotNull { (id,entries) ->
            val packages=entries.filter { it.getString("path").endsWith(".nbtheme",true) }
            val pkg=packages.firstOrNull { it.getString("path").endsWith("_43.nbtheme",true) }
                ?: packages.firstOrNull() ?: return@mapNotNull null
            val path=pkg.getString("path")
            val images=entries.map { it.getString("path") }.filter {
                it.substringAfterLast('.').lowercase() in listOf("png","jpg","jpeg","webp")
            }
            val preview=images.minByOrNull {
                val name=it.substringAfterLast('/').lowercase()
                when { name=="preview_2.png" -> 0; name.startsWith("preview") -> 1; else -> 2 }
            }
            val meta=defaults.find { it.id==id }
            val sha=pkg.getString("sha")
            require(sha.matches(Regex("[a-f0-9]{40}")))
            Wallpaper(id,meta?.title ?: id.replace('_',' ').replace('-',' '),
                meta?.description ?: "GitHub 仓库壁纸 · "+path.substringAfterLast('/'),
                pkg.getInt("size"),sha,path,preview)
        }.sortedWith(compareBy<Wallpaper> { order.indexOf(it.id).let { index -> if(index<0) 999 else index } }
            .thenBy { it.title.lowercase() }).also { require(it.isNotEmpty()) }
    }

    fun validate(item:Wallpaper,data:ByteArray):ByteArray {
        val digest=MessageDigest.getInstance("SHA-1")
        digest.update("blob ${data.size}\u0000".toByteArray())
        require(data.size==item.size && digest.digest(data).joinToString("") { "%02x".format(it) }==item.sha) {
            "壁纸版本已变化，请刷新市场"
        }
        return CustomThemeEngine.extractFromNbtheme(data).second
    }
}

private class MarketStore(val context:Context) {
    val dir=File(context.cacheDir,"wallpapers").apply { mkdirs() }
    val catalog=File(dir,"tree.json")
    val defaults=JSONArray(context.assets.open("market/catalog.json").bufferedReader().use { it.readText() }).let { a ->
        List(a.length()) { a.getJSONObject(it).run {
            Wallpaper(getString("id"),getString("title"),getString("description"),getInt("size"),getString("sha"))
        } }
    }
    fun cached(item:Wallpaper)=File(dir,item.sha+".nbtheme")
    private fun raw(path:String)="https://raw.githubusercontent.com/topangag/Ninebot_4.3/main/"+
        path.split('/').joinToString("/") { URLEncoder.encode(it,"UTF-8").replace("+","%20") }

    private suspend fun fetch(url:String,limit:Int,progress:(Int)->Unit={}):ByteArray {
        val connection=URL(url).openConnection() as HttpURLConnection
        connection.connectTimeout=8000
        connection.readTimeout=15000
        connection.setRequestProperty("User-Agent","Ninebot43-Android")
        try {
            check(connection.responseCode==200) { "GitHub HTTP "+connection.responseCode }
            return connection.inputStream.use { input ->
                val out=ByteArrayOutputStream()
                val buf=ByteArray(32768)
                while(true) {
                    currentCoroutineContext().ensureActive()
                    val n=input.read(buf)
                    if(n<0) break
                    require(out.size()+n<=limit) { "文件超过大小限制" }
                    out.write(buf,0,n)
                    progress(out.size())
                }
                out.toByteArray()
            }
        } finally { connection.disconnect() }
    }
    private fun write(target:File,bytes:ByteArray) {
        val temp=File.createTempFile("tmp",".part",dir)
        try { temp.writeBytes(bytes);check(temp.renameTo(target)) { "无法保存壁纸缓存" } }
        finally { temp.delete() }
    }
    suspend fun refresh():List<Wallpaper> {
        val bytes=fetch("https://api.github.com/repos/topangag/Ninebot_4.3/git/trees/main?recursive=1",8*1024*1024)
        return MarketCatalog.parse(bytes.decodeToString(),defaults).also { write(catalog,bytes) }
    }
    suspend fun load(item:Wallpaper,progress:(Int)->Unit):ByteArray {
        require(item.size in 1..CustomThemeEngine.MAX_NBTHEME_BYTES) { "主题超过 4 MiB" }
        val file=cached(item)
        if(file.exists()) {
            try { return MarketCatalog.validate(item,file.readBytes()) }
            catch(_:Exception) { file.delete() }
        }
        val bytes=fetch(raw(item.path),item.size,progress)
        return MarketCatalog.validate(item,bytes).also { write(file,bytes) }
    }
    suspend fun image(item:Wallpaper):android.graphics.Bitmap? {
        val file=File(dir,item.sha+".img")
        val bytes=if(file.exists()) file.readBytes() else item.preview?.let { fetch(raw(it),3*1024*1024) } ?: return null
        val options=BitmapFactory.Options().apply { inJustDecodeBounds=true }
        BitmapFactory.decodeByteArray(bytes,0,bytes.size,options)
        require(options.outWidth in 1..4096 && options.outHeight in 1..4096)
        options.inJustDecodeBounds=false
        options.inSampleSize=(maxOf(options.outWidth,options.outHeight)/480).coerceAtLeast(1)
        return BitmapFactory.decodeByteArray(bytes,0,bytes.size,options)?.also { if(!file.exists()) write(file,bytes) }
    }
}

@Composable
internal fun Segments(labels:List<String>,selected:Int,enabled:Boolean,choose:(Int)->Unit) {
    Row(Modifier.fillMaxWidth().background(Color(0xff29292d),RoundedCornerShape(10.dp)).padding(3.dp)) {
        labels.forEachIndexed { index,label ->
            Text(label,Modifier.weight(1f).background(if(index==selected) Color(0xff56565c) else Color.Transparent,
                RoundedCornerShape(8.dp)).clickable(enabled=enabled) { choose(index) }.padding(vertical=8.dp),
                textAlign=TextAlign.Center,style=MaterialTheme.typography.labelLarge,color=Color.White)
        }
    }
}

@Composable
internal fun MarketList(service:ProjectionService,host:String,slot:Int,busy:Boolean,setBusy:(Boolean)->Unit) {
    val context=LocalContext.current
    val store=remember { MarketStore(context.applicationContext) }
    val scope=rememberCoroutineScope()
    var items by remember { mutableStateOf(store.defaults) }
    var note by remember { mutableStateOf("正在刷新壁纸…") }
    var revision by remember { mutableIntStateOf(0) }
    var working by remember { mutableStateOf(false) }
    var current by remember { mutableStateOf("") }
    var feedback by remember { mutableStateOf("") }
    LaunchedEffect(revision) {
        working=true
        try {
            withContext(Dispatchers.IO) { runCatching { MarketCatalog.parse(store.catalog.readText(),store.defaults) }.getOrNull() }?.let { items=it }
            items=withContext(Dispatchers.IO) { store.refresh() }
            note="GitHub · 共 ${items.size} 款壁纸"
        } catch(e:CancellationException) { throw e }
        catch(_:Exception) { note="离线目录 · 可导入已下载的壁纸" }
        finally { working=false }
    }
    Row(Modifier.fillMaxWidth(),horizontalArrangement=Arrangement.SpaceBetween) {
        TextButton({ revision++ },enabled=!busy&&!working) { Text(if(working)"正在刷新…" else "刷新市场") }
        TextButton({
            scope.launch {
                working=true
                withContext(Dispatchers.IO) { store.dir.listFiles()?.forEach { it.delete() } }
                items=store.defaults;current="";note="已清除壁纸缓存";working=false
            }
        },enabled=!busy&&!working) { Text("清除壁纸缓存") }
    }
    Text(note,style=MaterialTheme.typography.bodySmall)
    items.chunked(2).forEach { pair ->
        Row(Modifier.fillMaxWidth(),horizontalArrangement=Arrangement.spacedBy(12.dp)) {
        pair.forEach { item -> key(item.sha,item.id) {
        val bitmap by produceState<android.graphics.Bitmap?>(null,item.preview) {
            withContext(Dispatchers.IO) {
                if(store.defaults.any { it.id==item.id }) value=runCatching {
                    context.assets.open("market/"+item.id+".png").use { BitmapFactory.decodeStream(it) }
                }.getOrNull()
                runCatching { store.image(item) }.getOrNull()?.let { value=it }
            }
        }
        val cached=store.cached(item).length()==item.size.toLong()
        Surface(modifier=Modifier.weight(1f),shape=RoundedCornerShape(16.dp),color=Color(0xff1c1c1e)) {
            Column(Modifier.fillMaxWidth().padding(10.dp),verticalArrangement=Arrangement.spacedBy(6.dp)) {
                bitmap?.let { Image(it.asImageBitmap(),item.title,Modifier.fillMaxWidth().aspectRatio(480f/272)) }
                Text(item.title,fontWeight=FontWeight.Bold,style=MaterialTheme.typography.titleSmall,maxLines=1,overflow=androidx.compose.ui.text.style.TextOverflow.Ellipsis)
                Text(item.description,minLines=2,maxLines=2,overflow=androidx.compose.ui.text.style.TextOverflow.Ellipsis,style=MaterialTheme.typography.bodySmall,color=Color.LightGray)
                Text((if(cached)"已下载 · " else "")+"${item.size/1024} KiB",style=MaterialTheme.typography.labelMedium)
                if(current==item.id) {
                    Text(feedback,style=MaterialTheme.typography.bodySmall)
                    if(service.ota.themeBusy) TextButton({ service.ota.stopThemeTransfer() }) { Text("停止主题传输") }
                }
                Button({
                    setBusy(true);current=item.id;feedback="正在校验壁纸…"
                    scope.launch {
                        try {
                            val rfs=withContext(Dispatchers.IO) { store.load(item) { feedback="正在下载 ${it*100/item.size}%" } }
                            feedback="已下载，正在连接仪表…"
                            val result=service.ota.themeTransfer(host) { wifi ->
                                CustomThemeEngine.pushRfs(host,CustomThemeEngine.TCP_PORT,rfs,slot=if(slot==0)null else slot-1,wifi=wifi) { n,total ->
                                    feedback="正在推送 ${n*100/total}%"
                                }
                            }
                            feedback="仪表已确认导入 · 第 ${result.first} 次加载"
                        } catch(e:CancellationException) { throw e }
                        catch(e:Exception) {
                            feedback=(if(store.cached(item).exists()) "已缓存，停车并连接仪表 Wi-Fi 后可重试。" else "下载失败。")+(e.message ?: "")
                        } finally { setBusy(false) }
                    }
                },Modifier.fillMaxWidth(),contentPadding=PaddingValues(4.dp),enabled=!busy,colors=ButtonDefaults.buttonColors(containerColor=Color(0xff0a84ff),contentColor=Color.White)) {
                    Text(if(cached)"一键导入" else "下载并导入")
                }
            }
        }
    } }
        if(pair.size==1) Spacer(Modifier.weight(1f))
        }
    }
}
