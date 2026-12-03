import { useEffect, useRef, useState, type ReactNode } from 'react';
import { Icon } from './Icons';

type CodeBlockProps = {
  code: string;
  filename: string;
  language?: 'nova' | 'shell' | 'text';
  terminal?: boolean;
};

const keywords = new Set([
  'catch', 'continue', 'else', 'error', 'false', 'fn', 'for', 'if', 'import',
  'let', 'nil', 'return', 'true', 'try', 'while',
]);

function highlightNova(code: string): ReactNode[] {
  const pattern = /(\/\/[^\n]*|"(?:\\.|[^"\\])*"|\b(?:catch|continue|else|error|false|fn|for|if|import|let|nil|return|true|try|while)\b|\b\d+(?:\.\d+)?\b|\b[A-Za-z_]\w*(?=\())/g;
  const nodes: ReactNode[] = [];
  let cursor = 0;

  for (const match of code.matchAll(pattern)) {
    const index = match.index;
    const token = match[0];
    if (index > cursor) nodes.push(code.slice(cursor, index));

    let className = 'fn';
    if (token.startsWith('//')) className = 'op';
    else if (token.startsWith('"')) className = 'str';
    else if (keywords.has(token)) className = 'kw';
    else if (/^\d/.test(token)) className = 'number';

    nodes.push(<span className={className} key={`${index}-${token}`}>{token}</span>);
    cursor = index + token.length;
  }

  if (cursor < code.length) nodes.push(code.slice(cursor));
  return nodes;
}

async function copyText(text: string) {
  if (navigator.clipboard && window.isSecureContext) {
    try {
      await navigator.clipboard.writeText(text);
      return;
    } catch {
      // Fall back to the selection-based copy path below.
    }
  }

  const field = document.createElement('textarea');
  field.value = text;
  field.style.position = 'fixed';
  field.style.opacity = '0';
  document.body.appendChild(field);
  field.select();
  const copied = document.execCommand('copy');
  field.remove();
  if (!copied) throw new Error('Copy unavailable');
}

export function CodeBlock({ code, filename, language = 'nova', terminal = false }: CodeBlockProps) {
  const [status, setStatus] = useState<'idle' | 'copied' | 'failed'>('idle');
  const resetTimer = useRef<number | undefined>(undefined);

  useEffect(() => () => window.clearTimeout(resetTimer.current), []);

  const handleCopy = async () => {
    try {
      await copyText(code);
      setStatus('copied');
    } catch {
      setStatus('failed');
    }
    window.clearTimeout(resetTimer.current);
    resetTimer.current = window.setTimeout(() => setStatus('idle'), 2000);
  };

  const label = status === 'copied' ? 'Copied!' : status === 'failed' ? 'Select to copy' : 'Copy';

  return (
    <div className={terminal ? 'terminal' : 'code-window'}>
      <div className={terminal ? 'terminal-top' : 'code-head'}>
        {!terminal && <><i className="window-dot" /><i className="window-dot" /><i className="window-dot" /></>}
        <span className="filename">{filename}</span>
        <button type="button" className={terminal ? 'copy' : undefined} onClick={handleCopy}>
          <Icon name={status === 'copied' ? 'check' : 'copy'} size={12} />
          {label}
        </button>
      </div>
      <pre data-copy-source><code>{language === 'nova' ? highlightNova(code) : code}</code></pre>
    </div>
  );
}