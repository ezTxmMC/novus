package de.eztxm.novus.syntax

import com.intellij.codeInsight.template.TemplateActionContext
import com.intellij.codeInsight.template.TemplateContextType
import de.eztxm.novus.lang.NovusLanguage
import de.eztxm.novus.lang.NvhLanguage
import de.eztxm.novus.lang.NvmdLanguage

class NovusLiveTemplateContext : TemplateContextType("Novus") {
    override fun isInContext(templateActionContext: TemplateActionContext): Boolean {
        val lang = templateActionContext.file.language
        return lang == NovusLanguage || lang == NvhLanguage || lang == NvmdLanguage
    }
}
