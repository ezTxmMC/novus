package dev.novuslang.intellij.syntax

import com.intellij.codeInsight.editorActions.SimpleTokenSetQuoteHandler
import com.intellij.lang.BracePair
import com.intellij.lang.Commenter
import com.intellij.lang.PairedBraceMatcher
import com.intellij.psi.PsiFile
import com.intellij.psi.tree.IElementType

class NovusCommenter : Commenter {
    override fun getLineCommentPrefix(): String = "// "
    override fun getBlockCommentPrefix(): String = "/* "
    override fun getBlockCommentSuffix(): String = " */"
    override fun getCommentedBlockCommentPrefix(): String? = null
    override fun getCommentedBlockCommentSuffix(): String? = null
}

class NovusBraceMatcher : PairedBraceMatcher {
    override fun getPairs(): Array<BracePair> = PAIRS
    override fun isPairedBracesAllowedBeforeType(lbraceType: IElementType, contextType: IElementType?): Boolean = true
    override fun getCodeConstructStart(file: PsiFile?, openingBraceOffset: Int): Int = openingBraceOffset

    companion object {
        private val PAIRS = arrayOf(
            BracePair(NovusTokenTypes.LBRACE, NovusTokenTypes.RBRACE, true),
            BracePair(NovusTokenTypes.LPAREN, NovusTokenTypes.RPAREN, false),
            BracePair(NovusTokenTypes.LBRACKET, NovusTokenTypes.RBRACKET, false)
        )
    }
}

class NovusQuoteHandler : SimpleTokenSetQuoteHandler(NovusTokenTypes.STRINGS)
