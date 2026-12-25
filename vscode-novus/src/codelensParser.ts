/** Pure scanner that locates runnable CodeLens targets in .nv and .nvh files. */

export type LensTargetKind = 'main' | 'test' | 'script' | 'component';

export interface LensTarget {
  kind: LensTargetKind;
  line: number;
  name?: string;
}

const MAIN_DECL_RE = /^\s*(?:async\s+)?method\s+main(?:\s*\([^)]*\))?(?:\s*:\s*[\w<>[\],\s]+)?\s*(?:\{|$)/;
const TEST_DECL_RE = /^\s*method\s+(test[A-Za-z0-9_]*)\s*(?:\(\s*\))?(?:\s*:\s*[\w<>[\],\s]+)?\s*(?:\{|$)/;
const TOP_EXEC_RE = /^\s*(?:println|print|eprintln|for|while|if|try|defer)\b/;
const TOP_CALL_RE = /^\s*[A-Za-z_]\w*(?:\.[A-Za-z_]\w*)*\s*\(/;
const DECL_START_RE = /^\s*(?:package|import|extern|define|method|async|var|final|private|public|protected|static|abstract|c\s*\{|cpp\s*\{|@)/;

export function isTestFileName(fileName: string): boolean {
  const base = fileName.split(/[\\/]/).pop() ?? fileName;
  return base.endsWith('_test.nv') || (base.startsWith('test_') && base.endsWith('.nv'));
}

export function isManifestFileName(fileName: string): boolean {
  const base = fileName.split(/[\\/]/).pop() ?? fileName;
  return base === 'project.nv';
}

/** Strips line/block comments, string literals, and char literals from one line, updating block-comment state. */
function stripLineComments(line: string, state: { inBlock: boolean }): string {
  let out = '';
  let inStr = false;
  let inChar = false;
  for (let i = 0; i < line.length; i++) {
    const ch = line[i];
    const next = line[i + 1] ?? '';
    if (state.inBlock) {
      if (ch === '*' && next === '/') {
        state.inBlock = false;
        i++;
      }
      continue;
    }
    if (inStr) {
      if (ch === '\\') {
        i++;
        continue;
      }
      if (ch === '"') inStr = false;
      continue;
    }
    if (inChar) {
      if (ch === '\\') {
        i++;
        continue;
      }
      if (ch === "'") inChar = false;
      continue;
    }
    if (ch === '/' && next === '/') break;
    if (ch === '/' && next === '*') {
      state.inBlock = true;
      i++;
      continue;
    }
    if (ch === '"') {
      inStr = true;
      continue;
    }
    if (ch === "'") {
      inChar = true;
      continue;
    }
    out += ch;
  }
  return out;
}

function countBraceDelta(cleaned: string): number {
  let delta = 0;
  for (let i = 0; i < cleaned.length; i++) {
    if (cleaned[i] === '{') delta++;
    else if (cleaned[i] === '}') delta--;
  }
  return delta;
}

export function findCodeLensTargets(text: string, fileName: string, languageId: string): LensTarget[] {
  if (languageId === 'novus-html' || languageId === 'novus-markdown' || languageId === 'nvmd') {
    return [{ kind: 'component', line: 0 }];
  }
  if (languageId !== 'novus' || isManifestFileName(fileName)) {
    return [];
  }

  const lines = text.split(/\r?\n/);
  const isTest = isTestFileName(fileName);
  const targets: LensTarget[] = [];
  const state = { inBlock: false };
  let depth = 0;
  let hasMain = false;
  let hasTopExec = lines[0]?.startsWith('#!') ?? false;
  let firstExecLine = hasTopExec ? 0 : -1;

  for (let i = 0; i < lines.length; i++) {
    const raw = lines[i];
    if (i === 0 && raw.startsWith('#!')) continue;
    const cleaned = stripLineComments(raw, state);
    const trimmed = cleaned.trim();

    if (depth === 0 && trimmed !== '') {
      if (MAIN_DECL_RE.test(cleaned)) {
        hasMain = true;
        targets.push({ kind: 'main', line: i, name: 'main' });
      } else if (isTest) {
        const match = TEST_DECL_RE.exec(cleaned);
        if (match) {
          targets.push({ kind: 'test', line: i, name: match[1] });
        }
      } else if (!DECL_START_RE.test(cleaned) && (TOP_EXEC_RE.test(cleaned) || TOP_CALL_RE.test(cleaned))) {
        hasTopExec = true;
        if (firstExecLine < 0) firstExecLine = i;
      }
    }

    depth = Math.max(0, depth + countBraceDelta(cleaned));
  }

  if (!hasMain && !isTest && hasTopExec && targets.length === 0) {
    targets.push({ kind: 'script', line: Math.max(0, firstExecLine) });
  }
  return targets;
}
