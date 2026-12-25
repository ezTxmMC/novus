package dev.novuslang.intellij.lang

import com.intellij.extapi.psi.PsiFileBase
import com.intellij.openapi.fileTypes.FileType
import com.intellij.psi.FileViewProvider

class NovusPsiFile(viewProvider: FileViewProvider) : PsiFileBase(viewProvider, NovusLanguage) {
    override fun getFileType(): FileType = NovusFileType
    override fun toString(): String = "Novus File"
}

class NvhPsiFile(viewProvider: FileViewProvider) : PsiFileBase(viewProvider, NvhLanguage) {
    override fun getFileType(): FileType = NvhFileType
    override fun toString(): String = "Novus HTML File"
}

class NvmdPsiFile(viewProvider: FileViewProvider) : PsiFileBase(viewProvider, NvmdLanguage) {
    override fun getFileType(): FileType = NvmdFileType
    override fun toString(): String = "Novus Markdown File"
}
