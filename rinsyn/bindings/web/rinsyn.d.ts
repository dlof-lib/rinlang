export interface Span { line: number; start: number; end: number; kind: number; mods: number }
export class RinSynDocument {
  setText(s: string): void; applyEdit(sl: number, sc: number, el: number, ec: number, text: string): void;
  spans(first?: number, last?: number): Span[]; lspTokens(): number[];
  symbols(): any[]; diagnostics(): any[]; folds(): any[]; free(): void;
}
export class RinSyn {
  static load(src: string | ArrayBuffer | Uint8Array): Promise<RinSyn>;
  version(): string; create(flags?: number): RinSynDocument; toHtml(src: string): string; kindName(k: number): string;
}
