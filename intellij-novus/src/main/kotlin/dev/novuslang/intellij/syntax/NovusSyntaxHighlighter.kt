package dev.novuslang.intellij.syntax

import com.intellij.lexer.Lexer
import com.intellij.openapi.editor.DefaultLanguageHighlighterColors
import com.intellij.openapi.editor.HighlighterColors
import com.intellij.openapi.editor.colors.TextAttributesKey
import com.intellij.openapi.editor.colors.TextAttributesKey.createTextAttributesKey
import com.intellij.openapi.fileTypes.SyntaxHighlighter
import com.intellij.openapi.fileTypes.SyntaxHighlighterBase
import com.intellij.openapi.fileTypes.SyntaxHighlighterFactory
import com.intellij.openapi.project.Project
import com.intellij.openapi.vfs.VirtualFile
import com.intellij.psi.tree.IElementType

object NovusHighlightKeys {
    val KEYWORD: TextAttributesKey = createTextAttributesKey("NOVUS_KEYWORD", DefaultLanguageHighlighterColors.KEYWORD)
    val PRIMITIVE_TYPE: TextAttributesKey = createTextAttributesKey("NOVUS_PRIMITIVE_TYPE", DefaultLanguageHighlighterColors.KEYWORD)
    val MANIFEST_DIRECTIVE: TextAttributesKey = createTextAttributesKey("NOVUS_MANIFEST_DIRECTIVE", DefaultLanguageHighlighterColors.METADATA)
    val TYPE_NAME: TextAttributesKey = createTextAttributesKey("NOVUS_TYPE_NAME", DefaultLanguageHighlighterColors.CLASS_NAME)
    val ANNOTATION: TextAttributesKey = createTextAttributesKey("NOVUS_ANNOTATION", DefaultLanguageHighlighterColors.METADATA)
    val IDENTIFIER: TextAttributesKey = createTextAttributesKey("NOVUS_IDENTIFIER", DefaultLanguageHighlighterColors.IDENTIFIER)
    val NUMBER: TextAttributesKey = createTextAttributesKey("NOVUS_NUMBER", DefaultLanguageHighlighterColors.NUMBER)
    val STRING: TextAttributesKey = createTextAttributesKey("NOVUS_STRING", DefaultLanguageHighlighterColors.STRING)
    val LINE_COMMENT: TextAttributesKey = createTextAttributesKey("NOVUS_LINE_COMMENT", DefaultLanguageHighlighterColors.LINE_COMMENT)
    val BLOCK_COMMENT: TextAttributesKey = createTextAttributesKey("NOVUS_BLOCK_COMMENT", DefaultLanguageHighlighterColors.BLOCK_COMMENT)
    val DOC_COMMENT: TextAttributesKey = createTextAttributesKey("NOVUS_DOC_COMMENT", DefaultLanguageHighlighterColors.DOC_COMMENT)
    val OPERATOR: TextAttributesKey = createTextAttributesKey("NOVUS_OPERATOR", DefaultLanguageHighlighterColors.OPERATION_SIGN)
    val BRACES: TextAttributesKey = createTextAttributesKey("NOVUS_BRACES", DefaultLanguageHighlighterColors.BRACES)
    val PARENTHESES: TextAttributesKey = createTextAttributesKey("NOVUS_PARENTHESES", DefaultLanguageHighlighterColors.PARENTHESES)
    val BRACKETS: TextAttributesKey = createTextAttributesKey("NOVUS_BRACKETS", DefaultLanguageHighlighterColors.BRACKETS)
    val PUNCTUATION: TextAttributesKey = createTextAttributesKey("NOVUS_PUNCTUATION", DefaultLanguageHighlighterColors.COMMA)
    val TAG_NAME: TextAttributesKey = createTextAttributesKey("NOVUS_TAG_NAME", DefaultLanguageHighlighterColors.MARKUP_TAG)
    val COMPONENT_TAG: TextAttributesKey = createTextAttributesKey("NOVUS_COMPONENT_TAG", DefaultLanguageHighlighterColors.CLASS_NAME)
    val ATTRIBUTE_NAME: TextAttributesKey = createTextAttributesKey("NOVUS_ATTRIBUTE_NAME", DefaultLanguageHighlighterColors.MARKUP_ATTRIBUTE)
    val DIRECTIVE: TextAttributesKey = createTextAttributesKey("NOVUS_DIRECTIVE", DefaultLanguageHighlighterColors.METADATA)
    val TEMPLATE_MARKER: TextAttributesKey = createTextAttributesKey("NOVUS_TEMPLATE_MARKER", DefaultLanguageHighlighterColors.TEMPLATE_LANGUAGE_COLOR)
    val MARKDOWN_HEADING: TextAttributesKey = createTextAttributesKey("NOVUS_MD_HEADING", DefaultLanguageHighlighterColors.CLASS_NAME)
    val MARKDOWN_CODE: TextAttributesKey = createTextAttributesKey("NOVUS_MD_CODE", DefaultLanguageHighlighterColors.STRING)
    val FRONTMATTER_KEY: TextAttributesKey = createTextAttributesKey("NOVUS_FRONTMATTER_KEY", DefaultLanguageHighlighterColors.INSTANCE_FIELD)
    val BAD_CHARACTER: TextAttributesKey = createTextAttributesKey("NOVUS_BAD_CHAR", HighlighterColors.BAD_CHARACTER)
}

private val KEY_MAP: Map<IElementType, Array<TextAttributesKey>> = mapOf(
    NovusTokenTypes.KEYWORD to arrayOf(NovusHighlightKeys.KEYWORD),
    NovusTokenTypes.BOOLEAN to arrayOf(NovusHighlightKeys.KEYWORD),
    NovusTokenTypes.NULL_LITERAL to arrayOf(NovusHighlightKeys.KEYWORD),
    NovusTokenTypes.PRIMITIVE_TYPE to arrayOf(NovusHighlightKeys.PRIMITIVE_TYPE),
    NovusTokenTypes.MANIFEST_DIRECTIVE to arrayOf(NovusHighlightKeys.MANIFEST_DIRECTIVE),
    NovusTokenTypes.TYPE_NAME to arrayOf(NovusHighlightKeys.TYPE_NAME),
    NovusTokenTypes.ANNOTATION to arrayOf(NovusHighlightKeys.ANNOTATION),
    NovusTokenTypes.IDENTIFIER to arrayOf(NovusHighlightKeys.IDENTIFIER),
    NovusTokenTypes.NUMBER to arrayOf(NovusHighlightKeys.NUMBER),
    NovusTokenTypes.STRING to arrayOf(NovusHighlightKeys.STRING),
    NovusTokenTypes.CHAR to arrayOf(NovusHighlightKeys.STRING),
    NovusTokenTypes.LINE_COMMENT to arrayOf(NovusHighlightKeys.LINE_COMMENT),
    NovusTokenTypes.SHEBANG to arrayOf(NovusHighlightKeys.LINE_COMMENT),
    NovusTokenTypes.BLOCK_COMMENT to arrayOf(NovusHighlightKeys.BLOCK_COMMENT),
    NovusTokenTypes.DOC_COMMENT to arrayOf(NovusHighlightKeys.DOC_COMMENT),
    NovusTokenTypes.OPERATOR to arrayOf(NovusHighlightKeys.OPERATOR),
    NovusTokenTypes.LBRACE to arrayOf(NovusHighlightKeys.BRACES),
    NovusTokenTypes.RBRACE to arrayOf(NovusHighlightKeys.BRACES),
    NovusTokenTypes.LPAREN to arrayOf(NovusHighlightKeys.PARENTHESES),
    NovusTokenTypes.RPAREN to arrayOf(NovusHighlightKeys.PARENTHESES),
    NovusTokenTypes.LBRACKET to arrayOf(NovusHighlightKeys.BRACKETS),
    NovusTokenTypes.RBRACKET to arrayOf(NovusHighlightKeys.BRACKETS),
    NovusTokenTypes.PUNCTUATION to arrayOf(NovusHighlightKeys.PUNCTUATION),
    NovusTokenTypes.TAG_NAME to arrayOf(NovusHighlightKeys.TAG_NAME),
    NovusTokenTypes.COMPONENT_TAG to arrayOf(NovusHighlightKeys.COMPONENT_TAG),
    NovusTokenTypes.ATTRIBUTE_NAME to arrayOf(NovusHighlightKeys.ATTRIBUTE_NAME),
    NovusTokenTypes.DIRECTIVE to arrayOf(NovusHighlightKeys.DIRECTIVE),
    NovusTokenTypes.TEMPLATE_MARKER to arrayOf(NovusHighlightKeys.TEMPLATE_MARKER),
    NovusTokenTypes.MARKDOWN_HEADING to arrayOf(NovusHighlightKeys.MARKDOWN_HEADING),
    NovusTokenTypes.MARKDOWN_CODE to arrayOf(NovusHighlightKeys.MARKDOWN_CODE),
    NovusTokenTypes.FRONTMATTER_KEY to arrayOf(NovusHighlightKeys.FRONTMATTER_KEY),
    NovusTokenTypes.BAD_CHARACTER to arrayOf(NovusHighlightKeys.BAD_CHARACTER)
)

open class NovusSyntaxHighlighter(private val lexerFactory: () -> Lexer = ::NovusLexer) : SyntaxHighlighterBase() {
    override fun getHighlightingLexer(): Lexer = lexerFactory()
    override fun getTokenHighlights(tokenType: IElementType): Array<TextAttributesKey> =
        KEY_MAP[tokenType] ?: TextAttributesKey.EMPTY_ARRAY
}

class NovusSyntaxHighlighterFactory : SyntaxHighlighterFactory() {
    override fun getSyntaxHighlighter(project: Project?, virtualFile: VirtualFile?): SyntaxHighlighter =
        NovusSyntaxHighlighter(::NovusLexer)
}

class NvhSyntaxHighlighterFactory : SyntaxHighlighterFactory() {
    override fun getSyntaxHighlighter(project: Project?, virtualFile: VirtualFile?): SyntaxHighlighter =
        NovusSyntaxHighlighter(::NvhLexer)
}

class NvmdSyntaxHighlighterFactory : SyntaxHighlighterFactory() {
    override fun getSyntaxHighlighter(project: Project?, virtualFile: VirtualFile?): SyntaxHighlighter =
        NovusSyntaxHighlighter(::NvmdLexer)
}
