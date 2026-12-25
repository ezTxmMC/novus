package dev.novuslang.intellij.lang

import com.intellij.lang.Language

object NovusLanguage : Language("Novus") {
    private fun readResolve(): Any = NovusLanguage
    override fun getDisplayName(): String = "Novus"
    override fun isCaseSensitive(): Boolean = true
}

object NvhLanguage : Language("NovusHTML") {
    private fun readResolve(): Any = NvhLanguage
    override fun getDisplayName(): String = "Novus HTML (nvh)"
    override fun isCaseSensitive(): Boolean = true
}

object NvmdLanguage : Language("NovusMarkdown") {
    private fun readResolve(): Any = NvmdLanguage
    override fun getDisplayName(): String = "Novus Markdown (nvmd)"
    override fun isCaseSensitive(): Boolean = true
}
