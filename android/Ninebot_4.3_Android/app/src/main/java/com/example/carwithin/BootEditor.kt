package com.example.carwithin

import android.content.Context
import android.graphics.Bitmap
import android.media.MediaMetadataRetriever
import android.net.Uri
import org.json.JSONObject
import java.io.*
import java.nio.ByteBuffer
import java.util.zip.*

internal object BootEditor {
    val rates=listOf(15,20,24,30)
    fun count(rfs:ByteArray)=if(rfs[6].toInt() and 4==0) 0 else rfs[35].toInt() and 63
    fun tier(rfs:ByteArray)=(rfs[35].toInt() and 255) ushr 6

    fun files(rfs:ByteArray):Map<String,ByteArray> {
        CustomThemeEngine.validateRfs(rfs)
        val rom=rfs.copyOfRange(4096,rfs.size)
        val words=ByteBuffer.wrap(rom)
        val seen=mutableSetOf<Int>()
        val names=mutableSetOf<String>()
        val result=mutableMapOf<String,ByteArray>()
        var remaining=rom.size
        fun end(offset:Int)=(offset until minOf(offset+32,rom.size)).first { rom[it]==0.toByte() }
        fun align(n:Int)=(n+15) and -16
        fun walk(first:Int,prefix:String,depth:Int) {
            var off=first
            while(off!=0) {
                require(depth<=4 && off in 32..rom.size-32 && off%16==0 && seen.size<1024 && seen.add(off))
                val last=end(off+16)
                val name=rom.decodeToString(off+16,last,true)
                require(name !in listOf("",".","..") && '/' !in name && '\\' !in name && names.add(prefix+name))
                val next=words.getInt(off)
                val start=align(last+1)
                val size=words.getInt(off+8)
                when(next and 7) {
                    1 -> walk(words.getInt(off+4),prefix+name+"/",depth+1)
                    2 -> {
                        require(size in 0..remaining && start+size<=rom.size)
                        result[prefix+name]=rom.copyOfRange(start,start+size)
                        remaining-=size
                    }
                    else -> error("资源目录无法编辑")
                }
                off=next and -16
            }
        }
        walk(align(end(16)+1),"",0)
        return result
    }

    fun edit(original:ByteArray,replacement:List<ByteArray>?,tier:Int):Pair<ByteArray,ByteArray> {
        val old=CustomThemeEngine.extractFromNbtheme(original).second
        val assets=files(old).toMutableMap()
        fun path(i:Int)="boot/"+i.toString().padStart(3,'0')+".jpg"
        val frames=replacement ?: List(count(old)) { assets.getValue(path(it)) }
        require(frames.size<=60 && tier in rates.indices)
        val zip=mutableMapOf<String,ByteArray>()
        ZipInputStream(original.inputStream()).use { input ->
            while(true) {
                val entry=input.nextEntry ?: break
                if(!entry.name.startsWith("boot/")) zip[entry.name]=CustomThemeEngine.readLimited(input,CustomThemeEngine.MAX_NBTHEME_BYTES)
            }
        }
        assets.keys.removeAll { it.startsWith("boot/") }
        frames.forEachIndexed { i,frame ->
            require(frame.size in 4..28672) { "开机帧超过 28 KiB" }
            assets[path(i)]=frame
            zip[path(i)]=frame
        }
        val rfs=old.copyOf(4096)+CustomThemeEngine.buildRomfs(assets)
        require(rfs.size<=CustomThemeEngine.MAX_PKG_BYTES) { "超过 2 MiB，请缩短视频" }
        rfs[6]=((old[6].toInt() and 251) or if(frames.isEmpty()) 0 else 4).toByte()
        rfs[35]=if(frames.isEmpty()) 0 else ((tier shl 6) or frames.size).toByte()
        val check=files(rfs)
        require(check.keys==assets.keys && assets.all { (key,data)->data.contentEquals(check[key]) })
        zip["compiled/active.rfs"]=rfs
        for(key in listOf("manifest.json","theme.json")) {
            val doc=JSONObject(zip[key]?.decodeToString() ?: continue)
            if(key=="manifest.json") {
                doc.put("has_boot_animation",frames.isNotEmpty()).put("rfs_size_bytes",rfs.size)
                    .put("rfs_bytes",rfs.size).put("rfs_crc32","0x%08X".format(CustomThemeEngine.crc32(rfs)))
            } else if(frames.isEmpty()) doc.remove("boot_animation")
            else doc.put("boot_animation",JSONObject().put("fps",rates[tier]).put("frame_count",frames.size))
            zip[key]=doc.toString().toByteArray()
        }
        val out=ByteArrayOutputStream()
        ZipOutputStream(out).use { stream ->
            for((key,data) in zip) {
                stream.putNextEntry(ZipEntry(key))
                stream.write(data)
                stream.closeEntry()
            }
        }
        val archive=out.toByteArray()
        require(CustomThemeEngine.extractFromNbtheme(archive).second.contentEquals(rfs))
        return rfs to archive
    }

    fun sample(context:Context,uri:Uri,tier:Int):List<ByteArray> {
        val video=MediaMetadataRetriever()
        try {
            video.setDataSource(context,uri)
            val duration=video.extractMetadata(MediaMetadataRetriever.METADATA_KEY_DURATION)?.toLongOrNull() ?: error("视频时长无效")
            val fps=rates[tier]
            return List((duration*fps/1000).coerceIn(1,45).toInt()) { i ->
                val time=i*1000000L/fps
                val raw=(if(android.os.Build.VERSION.SDK_INT>=27)
                    video.getScaledFrameAtTime(time,MediaMetadataRetriever.OPTION_CLOSEST,960,960)
                else video.getFrameAtTime(time,MediaMetadataRetriever.OPTION_CLOSEST)) ?: error("读取视频帧失败")
                val w=minOf(raw.width,(raw.height*480/272).coerceAtLeast(1))
                val h=minOf(raw.height,(raw.width*272/480).coerceAtLeast(1))
                val center=Bitmap.createBitmap(raw,(raw.width-w)/2,(raw.height-h)/2,w,h)
                val frame=Bitmap.createScaledBitmap(center,480,272,true)
                try {
                    val out=ByteArrayOutputStream()
                    for(q in 85 downTo 15 step 5) {
                        out.reset()
                        check(frame.compress(Bitmap.CompressFormat.JPEG,q,out))
                        if(out.size()<=28672) break
                    }
                    out.toByteArray()
                } finally {
                    frame.recycle()
                    if(center!==frame) center.recycle()
                    if(raw!==frame && raw!==center) raw.recycle()
                }
            }
        } finally { video.release() }
    }
}
