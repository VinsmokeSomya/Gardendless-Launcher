// SPDX-License-Identifier: Apache-2.0
// The window around this page (src/launcher/Toolbox.c). Both sides send small JSON texts; `kind` says what it is about.
export type Message =
  | { kind: 'state'; ready: boolean; version: string; tool: string }
  | { kind: 'progress'; at: number; of: number }
  | { kind: 'failed'; why: string }
  | { kind: 'opened'; tool: string; name: string; text: string }
  | { kind: 'keys'; keys: Record<string, string> }
  | { kind: 'tool'; tool: string }
  | { kind: 'used'; tool: string }
  | { kind: 'played' }
  | { kind: 'saved'; name: string }
  | { kind: 'told'; text: string };

const web = (window as any).chrome?.webview;
export const tell = (message: object) => web?.postMessage(JSON.stringify(message));
export const hear = (act: (message: Message) => void) => web?.addEventListener('message', (event: MessageEvent) => act(JSON.parse(event.data)));
