package dev.novuslang.intellij.lang

import com.intellij.extapi.psi.ASTWrapperPsiElement
import com.intellij.lang.ASTNode
import com.intellij.lang.ParserDefinition
import com.intellij.lang.PsiBuilder
import com.intellij.lang.PsiParser
import com.intellij.lexer.Lexer
import com.intellij.openapi.project.Project
import com.intellij.psi.FileViewProvider
import com.intellij.psi.PsiElement
import com.intellij.psi.PsiFile
import com.intellij.psi.tree.IElementType
import com.intellij.psi.tree.IFileElementType
import com.intellij.psi.tree.TokenSet
import dev.novuslang.intellij.syntax.NovusLexer
import dev.novuslang.intellij.syntax.NovusTokenTypes
import dev.novuslang.intellij.syntax.NvhLexer
import dev.novuslang.intellij.syntax.NvmdLexer

private class FlatTokenParser : PsiParser {
    override fun parse(root: IElementType, builder: PsiBuilder): ASTNode {
        val marker = builder.mark()
        while (!builder.eof()) {
            builder.advanceLexer()
        }
        marker.done(root)
        return builder.treeBuilt
    }
}

private val NOVUS_FILE_ELEMENT = IFileElementType(NovusLanguage)
private val NVH_FILE_ELEMENT = IFileElementType(NvhLanguage)
private val NVMD_FILE_ELEMENT = IFileElementType(NvmdLanguage)

class NovusParserDefinition : ParserDefinition {
    override fun createLexer(project: Project?): Lexer = NovusLexer()
    override fun createParser(project: Project?): PsiParser = FlatTokenParser()
    override fun getFileNodeType(): IFileElementType = NOVUS_FILE_ELEMENT
    override fun getCommentTokens(): TokenSet = NovusTokenTypes.COMMENTS
    override fun getStringLiteralElements(): TokenSet = NovusTokenTypes.STRINGS
    override fun createElement(node: ASTNode): PsiElement = ASTWrapperPsiElement(node)
    override fun createFile(viewProvider: FileViewProvider): PsiFile = NovusPsiFile(viewProvider)
}

class NvhParserDefinition : ParserDefinition {
    override fun createLexer(project: Project?): Lexer = NvhLexer()
    override fun createParser(project: Project?): PsiParser = FlatTokenParser()
    override fun getFileNodeType(): IFileElementType = NVH_FILE_ELEMENT
    override fun getCommentTokens(): TokenSet = NovusTokenTypes.COMMENTS
    override fun getStringLiteralElements(): TokenSet = NovusTokenTypes.STRINGS
    override fun createElement(node: ASTNode): PsiElement = ASTWrapperPsiElement(node)
    override fun createFile(viewProvider: FileViewProvider): PsiFile = NvhPsiFile(viewProvider)
}

class NvmdParserDefinition : ParserDefinition {
    override fun createLexer(project: Project?): Lexer = NvmdLexer()
    override fun createParser(project: Project?): PsiParser = FlatTokenParser()
    override fun getFileNodeType(): IFileElementType = NVMD_FILE_ELEMENT
    override fun getCommentTokens(): TokenSet = NovusTokenTypes.COMMENTS
    override fun getStringLiteralElements(): TokenSet = NovusTokenTypes.STRINGS
    override fun createElement(node: ASTNode): PsiElement = ASTWrapperPsiElement(node)
    override fun createFile(viewProvider: FileViewProvider): PsiFile = NvmdPsiFile(viewProvider)
}
