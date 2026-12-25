package dev.novuslang.intellij.syntax

import com.intellij.codeInsight.template.TemplateActionContext
import com.intellij.codeInsight.template.TemplateContextType
import dev.novuslang.intellij.lang.NovusLanguage
import dev.novuslang.intellij.lang.NvhLanguage
import dev.novuslang.intellij.lang.NvmdLanguage

class NovusLiveTemplateContext : TemplateContextType("Novus") {
    override fun isInContext(templateActionContext: TemplateActionContext): Boolean {
        val lang = templateActionContext.file.language
        return lang == NovusLanguage || lang == NvhLanguage || lang == NvmdLanguage
    }
}
