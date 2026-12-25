package dev.novuslang.intellij.lang

import com.intellij.openapi.fileTypes.LanguageFileType
import javax.swing.Icon

object NovusFileType : LanguageFileType(NovusLanguage) {
    override fun getName(): String = "Novus File"
    override fun getDescription(): String = "Novus programming language source file"
    override fun getDefaultExtension(): String = "nv"
    override fun getIcon(): Icon = NovusIcons.FILE
}

object NvhFileType : LanguageFileType(NvhLanguage) {
    override fun getName(): String = "Novus HTML File"
    override fun getDescription(): String = "Novus HTML reactive component (.nvh)"
    override fun getDefaultExtension(): String = "nvh"
    override fun getIcon(): Icon = NovusIcons.FILE
}

object NvmdFileType : LanguageFileType(NvmdLanguage) {
    override fun getName(): String = "Novus Markdown File"
    override fun getDescription(): String = "Novus Markdown component page (.nvmd)"
    override fun getDefaultExtension(): String = "nvmd"
    override fun getIcon(): Icon = NovusIcons.FILE
}
