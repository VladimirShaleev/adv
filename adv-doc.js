(() => {
  "use strict";

  const monacoVersion = "0.52.2";
  const monacoBaseUrl = `https://cdnjs.cloudflare.com/ajax/libs/monaco-editor/${monacoVersion}/min`;
  const initialFiles = {
    "main.adv": `import "std-io";

function fibonacci(n: int): int {
    if (n <= 1) {
        return n;
    }
    return fibonacci(n - 1) + fibonacci(n - 2);
}

var answer: int = fibonacci(8);
println("answer: " + answer as string);


import "closures.adv";

var search = find_ceil_sqrt(73);
println("smallest n where n*n >= " + search.result.target as string + ": " + search.result.candidate as string);
println("candidate squared: " + search.result.square as string);
println("recursive calls: " + search.calls as string);


import "asm.adt";

println("g_var + 2 = " + (g_var + 2) as string);

function sum_points() {
    var origin: Point;
    origin.x = 1.0;
    origin.y = 2.0;

    var offset: Point;
    offset.x = 3.0;
    offset.y = 4.0;

    var combined = add_points(origin, offset);
    print_point(combined);
}

sum_points();

print("progress: ");
var i = 0;
while (i < 10) {
    print(i as string);
    i = i + 1;
    wait 2000;
}
println("\\nend");
`,
    "asm.adt": `.header
    format: ADVT
    version: 0.2.4

.export
    module asm 0
    struct Point { x: float; y: float; }
    var g_var: int
    function add_points(left: Point, right: Point): Point
    function print_point(point: Point)

.text
    jump label

.function add_points (slots: 6, params: 4, rets: 2):
    push 0.0
    push 0.0
    pop_local 5
    pop_local 4
    push_local 0
    push_local 2
    add
    pop_local 4
    push_local 1
    push_local 3
    add
    pop_local 5
    push_local 4
    push_local 5
    ret

label:
    import std
    jump label2

.function print_point (slots: 2, params: 2):
    push "Point("
    push_local 0
    ftos
    add
    push ", "
    add
    push_local 1
    ftos
    add
    push ")"
    add
    call_native println
    ret

label2:
    push 5
    pop_global g_var
    push "g_var has been initialized with a value "
    push_global g_var
    itos
    add
    call_native println
    halt

;#########################################################
;################### original ADV code ###################
;#########################################################
; 
;  struct Point {
;      x: float;
;      y: float;
;  }
;  
;  function add_points(left: Point, right: Point): Point {
;      var result: Point;
;      result.x = left.x + right.x;
;      result.y = left.y + right.y;
;      return result;
;  }
;  
;  import "std";
;  
;  function print_point(point: Point) {
;      println("Point(" + (point.x as string) + ", " + (point.y as string) + ")");
;  }
;  
;  var g_var = 5;
;  println("g_var has been initialized with a value " + g_var as string);
; 
`,
    "closures.adv": `struct SearchResult {
    target: int;
    square: int;
    candidate: int;
}

struct SearchReport {
    calls: int;
    result: SearchResult;
}

function find_ceil_sqrt(target: int): SearchReport {
    var report: SearchReport;

    function search(left: int, right: int) {
        report.calls = report.calls + 1;
        if (left >= right) {
            report.result.candidate = left;
        } else {
            var middle: int = left + (right - left) / 2;
            if (middle * middle >= target) {
                search(left, middle);
            } else {
                search(middle + 1, right);
            }
        }
    }

    search(0, target);
    report.result.target = target;
    report.result.square = report.result.candidate * report.result.candidate;
    return report;
}
`
  };

  function initializeEditor() {
    const container = document.getElementById("adv-code-editor");
    if (!container) {
      return;
    }

    const status = document.getElementById("adv-editor-status");
    const fallback = document.getElementById("adv-editor-fallback");
    if (typeof window.require !== "function") {
      status.textContent = "The code editor could not be loaded. Check your connection and reload the page.";
      return;
    }

    window.MonacoEnvironment = {
      getWorkerUrl: () => {
        const workerSource = [
          `self.MonacoEnvironment = { baseUrl: '${monacoBaseUrl}/' };`,
          `importScripts('${monacoBaseUrl}/vs/base/worker/workerMain.js');`
        ].join("");
        return `data:text/javascript;charset=utf-8,${encodeURIComponent(workerSource)}`;
      }
    };

    window.require.config({ paths: { vs: `${monacoBaseUrl}/vs` } });
    window.require(["vs/editor/editor.main"], () => {
      const monaco = window.monaco;
      monaco.languages.register({ id: "adv" });
      monaco.languages.setLanguageConfiguration("adv", {
        comments: { lineComment: "//", blockComment: ["/*", "*/"] },
        brackets: [["{", "}"], ["[", "]"], ["(", ")"]],
        autoClosingPairs: [
          { open: "{", close: "}" },
          { open: "[", close: "]" },
          { open: "(", close: ")" },
          { open: "\"", close: "\"" }
        ],
        surroundingPairs: [
          { open: "{", close: "}" },
          { open: "[", close: "]" },
          { open: "(", close: ")" },
          { open: "\"", close: "\"" }
        ]
      });
      monaco.languages.setMonarchTokensProvider("adv", {
        keywords: [
          "import", "native", "function", "struct", "var", "as", "or", "and", "not",
          "if", "else", "while", "yield", "wait", "return", "array", "map", "of",
          "get", "set", "length", "copy", "remove", "contains", "clear",
          "sort", "reverse", "lowerbound", "upperbound", "keys", "values"
        ],
        typeKeywords: ["bool", "int", "float", "string"],
        tokenizer: {
          root: [
            [/\/\/.*$/, "comment"],
            [/\/\*/, { token: "comment", next: "@comment" }],
            [/"([^"\\]|\\.)*$/, "string.invalid"],
            [/"/, { token: "string.quote", next: "@string" }],
            [/\d+\.\d+([eE][-+]?\d+)?/, "number.float"],
            [/\d+/, "number"],
            [/:/, { token: "delimiter", next: "@type" }],
            [/[a-zA-Z_]\w*/, {
              cases: {
                "@keywords": "keyword",
                "@typeKeywords": "type",
                "true": "constant",
                "false": "constant",
                "@default": "identifier"
              }
            }],
            [/<<<|>>>|<<|>>|==|!=|<=|>=/, "operator"],
            [/[=+\-*\/%<>~|&^]/, "operator"],
            [/[{}()[\]]/, "@brackets"],
            [/[,:;]/, "delimiter"]
          ],
          type: [
            [/\s+/, ""],
            [/[a-zA-Z_]\w*/, {
              cases: {
                "@keywords": "keyword",
                "@typeKeywords": "type",
                "@default": "type"
              }
            }],
            [/[=;,){}]/, { token: "delimiter", next: "@pop" }],
            [/./, { token: "delimiter", next: "@pop" }]
          ],
          comment: [
            [/[^/*]+/, "comment"],
            [/\*\//, { token: "comment", next: "@pop" }],
            [/[/*]/, "comment"]
          ],
          string: [
            [/[^\\"]+/, "string"],
            [/\\./, "string.escape"],
            [/"/, { token: "string.quote", next: "@pop" }]
          ]
        }
      });
      monaco.languages.register({ id: "advt", extensions: [".adt", ".advt"] });
      monaco.languages.setLanguageConfiguration("advt", {
        comments: { lineComment: ";" },
        brackets: [["{", "}"], ["[", "]"], ["(", ")"]],
        autoClosingPairs: [
          { open: "{", close: "}" },
          { open: "[", close: "]" },
          { open: "(", close: ")" },
          { open: "\"", close: "\"" }
        ],
        surroundingPairs: [
          { open: "{", close: "}" },
          { open: "[", close: "]" },
          { open: "(", close: ")" },
          { open: "\"", close: "\"" }
        ]
      });
      monaco.languages.setMonarchTokensProvider("advt", {
        tokenizer: {
          root: [
            [/^\s*\.header\b/, { token: "section", switchTo: "@header" }],
            [/^\s*\.export\b/, { token: "section", switchTo: "@export" }],
            [/^\s*\.data\b/, { token: "section", switchTo: "@data" }],
            [/^\s*\.text\b/, { token: "section", switchTo: "@text" }],
            [/^\s*;.*$/, "comment"],
            [/^\s*\.function\b/, "section"],
            [/^([A-Za-z_@$][A-Za-z0-9_.$@]*)(:)/, ["label", "delimiter"]],
            [/^(\s+)([A-Za-z_]\w*)/, ["", "opcode"]],
            [/"/, { token: "string.quote", next: "@string" }],
            [/\d+\.\d+([eE][-+]?\d+)?/, "number.float"],
            [/\d+/, "number"],
            [/[A-Za-z_]\w*/, {
              cases: {
                "true": "constant",
                "false": "constant",
                "@default": "label"
              }
            }],
            [/[,:;(){}[\]]/, "delimiter"],
            [/[=+\-*\/%<>~|&^]/, "operator"]
          ],
          header: [
            [/^\s*\.header\b/, { token: "section", switchTo: "@header" }],
            [/^\s*\.export\b/, { token: "section", switchTo: "@export" }],
            [/^\s*\.data\b/, { token: "section", switchTo: "@data" }],
            [/^\s*\.text\b/, { token: "section", switchTo: "@text" }],
            [/^\s*;.*$/, "comment"],
            [/[A-Za-z_]\w*(?=\s*:)/, "property"],
            [/:/, "delimiter"],
            [/"(?:\\.|[^"\\])*"/, "string"],
            [/\d+\.\d+([eE][-+]?\d+)?/, "number.float"],
            [/\d+/, "number"],
            [/[A-Za-z_]\w*/, "value"],
            [/[,:;(){}]/, "delimiter"]
          ],
          export: [
            [/^\s*\.header\b/, { token: "section", switchTo: "@header" }],
            [/^\s*\.export\b/, { token: "section", switchTo: "@export" }],
            [/^\s*\.data\b/, { token: "section", switchTo: "@data" }],
            [/^\s*\.text\b/, { token: "section", switchTo: "@text" }],
            [/^\s*;.*$/, "comment"],
            [/\b(var)(\s+)([A-Za-z_]\w*)/, ["keyword", "", "label"]],
            [/[A-Za-z_]\w*(?=\s*:)/, "property"],
            [/:/, { token: "delimiter", next: "@exportType" }],
            [/\b(?:module|native|function|struct)\b/, "keyword"],
            [/"(?:\\.|[^"\\])*"/, "string"],
            [/\d+\.\d+([eE][-+]?\d+)?/, "number.float"],
            [/\d+/, "number"],
            [/[A-Za-z_]\w*/, {
              cases: {
                "true": "constant",
                "false": "constant",
                "@default": "label"
              }
            }],
            [/[,:;(){}]/, "delimiter"]
          ],
          exportType: [
            [/^/, { token: "", next: "@pop" }],
            [/\s+/, ""],
            [/[A-Za-z_]\w*/, {
              cases: {
                "array": "keyword",
                "map": "keyword",
                "of": "keyword",
                "@default": "type"
              }
            }],
            [/[;,)}]/, { token: "delimiter", next: "@pop" }],
            [/./, { token: "delimiter", next: "@pop" }]
          ],
          data: [
            [/^\s*\.header\b/, { token: "section", switchTo: "@header" }],
            [/^\s*\.export\b/, { token: "section", switchTo: "@export" }],
            [/^\s*\.data\b/, { token: "section", switchTo: "@data" }],
            [/^\s*\.text\b/, { token: "section", switchTo: "@text" }],
            [/^\s*;.*$/, "comment"],
            [/^([A-Za-z_@$][A-Za-z0-9_.$@]*)(:)/, ["label", "delimiter"]],
            [/"(?:\\.|[^"\\])*"/, "string"],
            [/\d+\.\d+([eE][-+]?\d+)?/, "number.float"],
            [/\d+/, "number"],
            [/[,:;(){}]/, "delimiter"]
          ],
          text: [
            [/^\s*\.header\b/, { token: "section", switchTo: "@header" }],
            [/^\s*\.export\b/, { token: "section", switchTo: "@export" }],
            [/^\s*\.data\b/, { token: "section", switchTo: "@data" }],
            [/^\s*\.text\b/, { token: "section", switchTo: "@text" }],
            [/^\s*;.*$/, "comment"],
            [/^\s*\.function\b/, "section"],
            [/^([A-Za-z_@$][A-Za-z0-9_.$@]*)(:)/, ["label", "delimiter"]],
            [/^(\s+)([A-Za-z_]\w*)/, ["", "opcode"]],
            [/[A-Za-z_]\w*(?=\s*:)/, "property"],
            [/"/, { token: "string.quote", next: "@string" }],
            [/\d+\.\d+([eE][-+]?\d+)?/, "number.float"],
            [/\d+/, "number"],
            [/[A-Za-z_]\w*/, {
              cases: {
                "true": "constant",
                "false": "constant",
                "@default": "label"
              }
            }],
            [/[,:;(){}]/, "delimiter"],
            [/[=+\-*\/%<>~|&^]/, "operator"]
          ],
          string: [
            [/[^\\"]+/, "string"],
            [/\\./, "string.escape"],
            [/"/, { token: "string.quote", next: "@pop" }]
          ]
        }
      });
      monaco.editor.defineTheme("adv-playground-light", {
        base: "vs",
        inherit: true,
        rules: [
          { token: "section", foreground: "8a3fa0" },
          { token: "label", foreground: "006a8a" },
          { token: "opcode", foreground: "795e26" },
          { token: "keyword", foreground: "0000ff" },
          { token: "type", foreground: "267f99" },
          { token: "value", foreground: "267f99" },
          { token: "property", foreground: "0451a5" },
          { token: "number", foreground: "098658" },
          { token: "number.float", foreground: "098658" },
          { token: "constant", foreground: "098658" }
        ],
        colors: {}
      });
      monaco.editor.defineTheme("adv-playground-dark", {
        base: "vs-dark",
        inherit: true,
        rules: [
          { token: "section", foreground: "c586c0" },
          { token: "label", foreground: "9cdcfe" },
          { token: "opcode", foreground: "dcdcaa" },
          { token: "keyword", foreground: "569cd6" },
          { token: "type", foreground: "4ec9b0" },
          { token: "value", foreground: "4ec9b0" },
          { token: "property", foreground: "9cdcfe" },
          { token: "number", foreground: "b5cea8" },
          { token: "number.float", foreground: "b5cea8" },
          { token: "constant", foreground: "569cd6" }
        ],
        colors: {}
      });

      const explorer = document.getElementById("adv-file-tree");
      const tabsContainer = document.getElementById("adv-editor-tabs");
      const newFileForm = document.getElementById("adv-new-file-form");
      const newFilePath = document.getElementById("adv-new-file-path");
      const deleteFileDialog = document.getElementById("adv-delete-file-dialog");
      const deleteFileMessage = document.getElementById("adv-delete-file-message");
      const models = new Map();
      const originalContents = new Map(Object.entries(initialFiles));
      const viewStates = new Map();
      const openFiles = [];
      const compileButton = document.getElementById("adv-editor-compile");
      const runButton = document.getElementById("adv-editor-run");
      const runningIndicator = document.getElementById("adv-editor-running");
      const originalPageTitle = document.title;
      const compilerOutput = document.getElementById("adv-compiler-output");
      const compilerMessages = document.getElementById("adv-compiler-messages");
      const compilerAssembly = document.getElementById("adv-compiler-assembly");
      const compilerPlaceholder = compilerAssembly.firstElementChild.cloneNode(true);
      const runtimeOutput = document.getElementById("adv-runtime-output");
      const runtimeStdout = document.getElementById("adv-runtime-stdout");
      const maxRuntimeOutputLines = 200;
      const maxRuntimeOutputMessages = 10000;
      const maxRuntimeOutputCharacters = 1024 * 1024;
      const asmSections = new Set([".header", ".export", ".data", ".text"]);
      let activeFile;
      let pendingDelete;
      let editor;
      let compilerPromise;
      let vmPromise;
      let executionVM;
      let executionFrame;
      let executionStopped = true;
      let runtimeOutputLines = [];
      let runtimeOutputLineCount = 0;
      let runtimeOutputFrame;
      let runtimeOutputMessageCount = 0;
      let runtimeOutputCharacterCount = 0;
      let runtimeOutputSuppressed = false;

      function formatCompilerMessage(message) {
        const statusCode = message.status.value;
        const severity = message.isError ? "Error" : statusCode === 1001 ? "Note" : "Warning";
        const location = message.filename
          ? `${message.filename}${message.line ? `:${message.line}` : ""}${message.column ? `:${message.column}` : ""}: `
          : "";
        return `${location}${severity}: ${message.message}`;
      }

      function appendAsmToken(parent, className, value) {
        if (!value) {
          return;
        }
        if (!className) {
          parent.append(document.createTextNode(value));
          return;
        }
        const token = document.createElement("span");
        token.className = className;
        token.textContent = value;
        parent.append(token);
      }

      function appendAsmTokens(line, text, section) {
        const pattern = /\s+|[A-Za-z_@$][A-Za-z0-9_.$@]*|-?\d+(?:\.\d+)*|"(?:\\.|[^"\\])*"|[^\s]/gy;
        let lastIndex = 0;
        let match;
        let inType = false;
        while ((match = pattern.exec(text))) {
          const value = match[0];
          if (/^\s+$/.test(value)) {
            appendAsmToken(line, "", value);
            lastIndex = pattern.lastIndex;
            continue;
          }
          appendAsmToken(line, "", text.slice(lastIndex, match.index));
          const next = text.slice(pattern.lastIndex).match(/^\s*:/);
          const isType = section === ".export" && inType && value !== ":";
          let className = "";
          if (value.startsWith("\"")) {
            className = "asm-string";
          } else if (/^-?\d/.test(value)) {
            className = "asm-number";
          } else if (/^[A-Za-z_@$]/.test(value)) {
            if (isType) {
              className = ["array", "map", "of"].includes(value) ? "asm-keyword" : "asm-type";
            } else if (section === ".export" && value === "module") {
              className = "asm-keyword";
            } else if (section === ".export" && ["var", "native", "function", "struct"].includes(value)) {
              className = "asm-keyword";
            } else if (section === ".export" && ["array", "map", "of"].includes(value)) {
              className = "asm-keyword";
            } else if (section === ".export" && ["bool", "int", "float", "string"].includes(value)) {
              className = "asm-type";
            } else if (section === ".header") {
              className = next ? "asm-property" : "asm-value";
            } else if (/^(depth|slots|params|rets)$/.test(value) && next) {
              className = "asm-property";
            } else if (/^(true|false)$/.test(value)) {
              className = "asm-constant";
            } else if (next) {
              className = "asm-property";
            } else {
              className = "asm-label";
            }
          } else if (/^[,:()]$/.test(value)) {
            className = "asm-punctuation";
          }
          appendAsmToken(line, className, value);
          if (section === ".export") {
            if (value === ":") {
              inType = true;
            } else if (inType && [",", ";", ")", "}"].includes(value)) {
              inType = false;
            }
          }
          lastIndex = pattern.lastIndex;
        }
        appendAsmToken(line, "", text.slice(lastIndex));
      }

      function highlightAssembly(code, text) {
        let section = "";
        const fragment = document.createDocumentFragment();
        text.split("\n").forEach((sourceLine, index, lines) => {
          const line = document.createElement("span");
          line.className = "asm-line";
          const trimmed = sourceLine.trim();
          if (asmSections.has(trimmed)) {
            section = trimmed;
            appendAsmToken(line, "asm-section", sourceLine);
          } else if (/^\s*\.function\b/.test(sourceLine)) {
            const match = sourceLine.match(/^(\s*)(\.function)(\s+)([A-Za-z_@$][A-Za-z0-9_.$@]*)(.*)$/);
            if (match) {
              appendAsmToken(line, "", match[1]);
              appendAsmToken(line, "asm-section", match[2]);
              appendAsmToken(line, "", match[3]);
              appendAsmToken(line, "asm-label", match[4]);
              appendAsmTokens(line, match[5], section);
            } else {
              appendAsmToken(line, "asm-section", sourceLine);
            }
          } else if ([".text", ".data"].includes(section) && /^\s*[A-Za-z_@$][A-Za-z0-9_.$@]*:/.test(sourceLine)) {
            const match = sourceLine.match(/^(\s*)([A-Za-z_@$][A-Za-z0-9_.$@]*)(:)(.*)$/);
            appendAsmToken(line, "", match[1]);
            appendAsmToken(line, "asm-label", match[2]);
            appendAsmToken(line, "asm-punctuation", match[3]);
            appendAsmTokens(line, match[4], section);
          } else if (section === ".export" && /^\s*(var|native|function|struct)\b/.test(sourceLine)) {
            const match = sourceLine.match(/^(\s*)(var|native|function|struct)(\s+)([A-Za-z_@$][A-Za-z0-9_.$@]*)(.*)$/);
            if (match) {
              appendAsmToken(line, "", match[1]);
              appendAsmToken(line, "asm-keyword", match[2]);
              appendAsmToken(line, "", match[3]);
              appendAsmToken(line, "asm-label", match[4]);
              appendAsmTokens(line, match[5], section);
            } else {
              appendAsmTokens(line, sourceLine, section);
            }
          } else if (/^\s*module\b/.test(sourceLine) && section === ".export") {
            appendAsmTokens(line, sourceLine, section);
          } else if (section === ".header" && /^\s*[A-Za-z_]\w*\s*:/.test(sourceLine)) {
            appendAsmTokens(line, sourceLine, section);
          } else if (/^\s+\S/.test(sourceLine)) {
            const match = sourceLine.match(/^(\s*)(\S+)(.*)$/);
            appendAsmToken(line, "", match[1]);
            appendAsmToken(line, "asm-opcode", match[2]);
            appendAsmTokens(line, match[3], section);
          } else {
            appendAsmToken(line, "", sourceLine);
          }
          fragment.append(line);
          if (index < lines.length - 1) {
            fragment.append(document.createTextNode("\n"));
          }
        });
        code.replaceChildren(fragment);
      }

      function showCompilerOutput(outputs) {
        compilerAssembly.replaceChildren();
        outputs.forEach(output => {
          const section = document.createElement("section");
          section.className = "adv-compiler-file";
          const heading = document.createElement("h3");
          heading.textContent = output.name;
          const code = document.createElement("pre");
          const highlighted = document.createElement("code");
          highlighted.className = "language-adv-asm";
          highlightAssembly(highlighted, output.text);
          code.append(highlighted);
          section.append(heading, code);
          compilerAssembly.append(section);
        });
      }

      function restoreCompilerPlaceholder() {
        compilerMessages.textContent = "";
        compilerAssembly.replaceChildren(compilerPlaceholder.cloneNode(true));
        compilerOutput.hidden = false;
      }

      async function compileActiveFile() {
        compilerAssembly.replaceChildren();
        compilerMessages.textContent = "";
        compilerOutput.hidden = true;
        if (!activeFile || !models.has(activeFile)) {
          status.textContent = "Open a file before compiling.";
          return;
        }

        compileButton.disabled = true;
        status.textContent = "Compiling...";
        let options;
        let result;
        try {
          if (!compilerPromise) {
            compilerPromise = import("./adv-js.esm.mjs")
              .then(({ default: initializeCompiler }) => initializeCompiler())
              .then(module => ({ module, compiler: new module.Compiler() }))
              .catch(error => {
                compilerPromise = undefined;
                throw error;
              });
          }
          const { module, compiler } = await compilerPromise;
          const sources = [
            { name: activeFile, data: models.get(activeFile).getValue() },
            ...[...models.entries()]
              .filter(([file]) => file !== activeFile)
              .map(([name, model]) => ({ name, data: model.getValue() }))
          ];
          const outputs = [];
          options = new module.Options();
          options.outputFormat = module.Format.TEXT;
          options.writer = source => {
            const text = typeof source.data === "string"
              ? source.data
              : new TextDecoder().decode(source.data);
            outputs.push({ name: source.name, text });
          };
          result = compiler.compile(null, sources, options);
          compilerMessages.textContent = result.messages.map(formatCompilerMessage).join("\n");
          if (result.hasErrors) {
            compilerOutput.hidden = false;
            status.textContent = "Compilation failed.";
            return;
          }
          showCompilerOutput(outputs);
          compilerOutput.hidden = false;
          const details = [];
          if (result.hasWarnings) {
            details.push("warnings");
          }
          if (result.hasNotes) {
            details.push("notes");
          }
          status.textContent = details.length
            ? `Compilation succeeded with ${details.join(" and ")}`
            : "Compilation succeeded";
        } catch (error) {
          compilerAssembly.replaceChildren();
          compilerMessages.textContent = error instanceof Error ? error.message : String(error);
          compilerOutput.hidden = false;
          status.textContent = "Compilation failed";
        } finally {
          if (result) {
            result.delete();
          }
          if (options) {
            options.delete();
          }
          compileButton.disabled = false;
        }
      }

      function getModuleName(file) {
        const filename = file.split(/[\\/]/).pop();
        const extension = filename.lastIndexOf(".");
        const stem = extension > 0 ? filename.slice(0, extension) : filename;
        let name = "";
        let previousCharacter = "";
        for (const character of stem) {
          if (/[A-Za-z0-9]/.test(character)) {
            name += character.toLowerCase();
          } else if (previousCharacter !== "_") {
            name += "_";
          }
          previousCharacter = character;
        }
        return name.replace(/^_+|_+$/g, "");
      }

      async function compileWorkspace() {
        if (!compilerPromise) {
          compilerPromise = import("./adv-js.esm.mjs")
            .then(({ default: initializeCompiler }) => initializeCompiler())
            .then(module => ({ module, compiler: new module.Compiler() }))
            .catch(error => {
              compilerPromise = undefined;
              throw error;
            });
        }
        const { module, compiler } = await compilerPromise;
        const sources = [...models.entries()].map(([name, model]) => ({ name, data: model.getValue() }));
        const bytecodes = new Map();
        const messages = [];
        let hasErrors = false;
        const options = new module.Options();
        options.outputFormat = module.Format.BINARY;
        try {
          for (const [file] of models) {
            let currentOutput;
            options.writer = source => {
              currentOutput = { name: source.name, data: new Uint8Array(source.data).slice() };
            };
            const result = compiler.compile(file, sources, options);
            try {
              messages.push(...result.messages.map(formatCompilerMessage));
              hasErrors = hasErrors || result.hasErrors;
            } finally {
              result.delete();
            }
            if (currentOutput) {
              if (bytecodes.has(currentOutput.name)) {
                throw new Error(`Multiple workspace files resolve to module "${currentOutput.name}".`);
              }
              bytecodes.set(currentOutput.name, currentOutput.data);
            }
          }
        } finally {
          options.delete();
        }
        return { bytecodes, hasErrors, messages };
      }

      async function initializeVM() {
        if (!vmPromise) {
          vmPromise = import("./vm-js.esm.mjs")
            .then(({ default: initialize }) => initialize())
            .catch(error => {
              vmPromise = undefined;
              throw error;
            });
        }
        return vmPromise;
      }

      function countRuntimeOutputLines(text) {
        let count = 0;
        for (let index = 0; index < text.length; index++) {
          if (text.charCodeAt(index) === 10) {
            count++;
          }
        }
        return count + (text.length > 0 && text.charCodeAt(text.length - 1) !== 10 ? 1 : 0);
      }

      function keepLastRuntimeOutputLines(text, count) {
        const endsWithNewline = text.endsWith("\n");
        const lines = text.split("\n");
        if (endsWithNewline) {
          lines.pop();
        }
        return `${lines.slice(-count).join("\n")}${endsWithNewline ? "\n" : ""}`;
      }

      function scheduleRuntimeOutputRender() {
        if (runtimeOutputFrame === undefined) {
          runtimeOutputFrame = requestAnimationFrame(() => {
            runtimeOutputFrame = undefined;
            const fragment = document.createDocumentFragment();
            runtimeOutputLines.forEach(({ text, count }) => {
              fragment.append(document.createTextNode(count > 1 ? `(${count}) ${text}` : text));
            });
            runtimeStdout.replaceChildren(fragment);
            runtimeStdout.scrollTop = runtimeStdout.scrollHeight;
          });
        }
      }

      function trimRuntimeOutputLines() {
        while (runtimeOutputLineCount > maxRuntimeOutputLines) {
          const firstLine = runtimeOutputLines[0];
          const excessLines = runtimeOutputLineCount - maxRuntimeOutputLines;
          if (firstLine.lineCount <= excessLines) {
            runtimeOutputLines.shift();
            runtimeOutputLineCount -= firstLine.lineCount;
          } else {
            firstLine.text = keepLastRuntimeOutputLines(firstLine.text, firstLine.lineCount - excessLines);
            firstLine.lineCount = countRuntimeOutputLines(firstLine.text);
            runtimeOutputLineCount -= excessLines;
          }
        }
      }

      function appendRuntimeOutputEntry(text) {
        if (!text) {
          return;
        }
        const lastLine = runtimeOutputLines[runtimeOutputLines.length - 1];
        if (lastLine && lastLine.text === text) {
          lastLine.count++;
        } else {
          const lineCount = countRuntimeOutputLines(text);
          runtimeOutputLines.push({ text, count: 1, lineCount });
          runtimeOutputLineCount += lineCount;
          trimRuntimeOutputLines();
        }
        scheduleRuntimeOutputRender();
      }

      function suppressRuntimeOutput() {
        if (!runtimeOutputSuppressed) {
          runtimeOutputSuppressed = true;
          appendRuntimeOutputEntry("[Further runtime output suppressed.]\n");
        }
      }

      function appendRuntimeOutput(text, newline = false) {
        if (runtimeOutputSuppressed) {
          return;
        }
        if (runtimeOutputMessageCount >= maxRuntimeOutputMessages ||
            runtimeOutputCharacterCount >= maxRuntimeOutputCharacters) {
          suppressRuntimeOutput();
          return;
        }

        const message = `${String(text)}${newline ? "\n" : ""}`;
        const remainingCharacters = maxRuntimeOutputCharacters - runtimeOutputCharacterCount;
        const visibleMessage = message.slice(0, remainingCharacters);
        runtimeOutputMessageCount++;
        runtimeOutputCharacterCount += visibleMessage.length;

        const lineCount = countRuntimeOutputLines(visibleMessage);
        const boundedMessage = lineCount > maxRuntimeOutputLines
          ? `[Earlier lines omitted]\n${keepLastRuntimeOutputLines(visibleMessage, maxRuntimeOutputLines - 1)}`
          : visibleMessage;
        appendRuntimeOutputEntry(boundedMessage);

        if (visibleMessage.length < message.length ||
            runtimeOutputMessageCount >= maxRuntimeOutputMessages ||
            runtimeOutputCharacterCount >= maxRuntimeOutputCharacters) {
          suppressRuntimeOutput();
        }
      }

      function clearRuntimeOutput() {
        if (runtimeOutputFrame !== undefined) {
          cancelAnimationFrame(runtimeOutputFrame);
          runtimeOutputFrame = undefined;
        }
        runtimeOutputLines = [];
        runtimeOutputLineCount = 0;
        runtimeOutputMessageCount = 0;
        runtimeOutputCharacterCount = 0;
        runtimeOutputSuppressed = false;
        runtimeStdout.replaceChildren();
      }

      function setExecutionIndicator(running) {
        runButton.textContent = running ? "Stop" : "Run";
        runButton.classList.toggle("is-running", running);
        runningIndicator.hidden = !running;
        document.title = running ? `Running | ${originalPageTitle}` : originalPageTitle;
      }

      function finishExecution(vm, message) {
        if (executionVM !== vm) {
          return;
        }
        executionStopped = true;
        if (executionFrame !== undefined) {
          cancelAnimationFrame(executionFrame);
          executionFrame = undefined;
        }
        executionVM = undefined;
        setExecutionIndicator(false);
        vm.delete();
        runButton.disabled = false;
        compileButton.disabled = false;
        status.textContent = message;
      }

      function stopExecution() {
        if (executionVM) {
          finishExecution(executionVM, "Execution stopped.");
        }
      }

      async function startExecution() {
        if (!activeFile || !models.has(activeFile)) {
          status.textContent = "Open a file before running.";
          return;
        }
        const entryModule = getModuleName(activeFile);
        compileButton.disabled = true;
        runButton.disabled = true;
        status.textContent = "Compiling workspace...";
        clearRuntimeOutput();
        runtimeOutput.hidden = true;

        let vm;
        try {
          const { bytecodes, hasErrors, messages } = await compileWorkspace();
          compilerMessages.textContent = messages.join("\n");
          if (hasErrors) {
            compilerAssembly.replaceChildren();
            compilerOutput.hidden = false;
            status.textContent = "Compilation failed.";
            return;
          }
          if (!bytecodes.has(entryModule)) {
            throw new Error(`No bytecode was generated for module "${entryModule}".`);
          }

          compilerAssembly.replaceChildren();
          compilerOutput.hidden = messages.length === 0;
          runtimeOutput.hidden = false;
          const { VM } = await initializeVM();
          vm = new VM();
          vm.maxIterationsPerStep = 5000;
          vm.importer = moduleName => bytecodes.get(moduleName);
          vm.registerNative("print", (_thread, _native, text) => appendRuntimeOutput(text));
          vm.registerNative("println", (_thread, _native, text) => appendRuntimeOutput(text, true));
          vm.logger = (_thread, instruction, message) => {
            appendRuntimeOutput(`VM ${instruction}: ${message}\n`);
          };

          const script = vm.loadScript(bytecodes.get(entryModule));
          if (!script) {
            throw new Error(`Failed to load module "${entryModule}".`);
          }
          const thread = vm.runThread(script);
          if (!thread) {
            throw new Error(`Failed to start module "${entryModule}".`);
          }

          executionVM = vm;
          executionStopped = false;
          setExecutionIndicator(true);
          runButton.disabled = false;
          status.textContent = "Running...";

          const stepMs = 16;
          const maxCatchUpSteps = 5;
          let previousTime = performance.now();
          let lag = 0;
          const tickFrame = now => {
            if (executionStopped || executionVM !== vm) {
              return;
            }
            try {
              lag += now - previousTime;
              previousTime = now;
              let updates = 0;
              while (lag >= stepMs && updates < maxCatchUpSteps && !executionStopped) {
                if (!vm.tick(stepMs)) {
                  finishExecution(vm, "Execution completed.");
                  return;
                }
                lag -= stepMs;
                updates++;
              }
              if (lag >= stepMs) {
                lag %= stepMs;
              }
              executionFrame = requestAnimationFrame(tickFrame);
            } catch (error) {
              appendRuntimeOutput(`${error instanceof Error ? error.message : String(error)}\n`);
              finishExecution(vm, "Execution failed.");
            }
          };
          executionFrame = requestAnimationFrame(tickFrame);
        } catch (error) {
          if (vm) {
            if (executionVM === vm) {
              finishExecution(vm, "Execution failed.");
            } else {
              vm.delete();
            }
          }
          compilerMessages.textContent = error instanceof Error ? error.message : String(error);
          compilerAssembly.replaceChildren();
          compilerOutput.hidden = false;
          runtimeOutput.hidden = true;
          status.textContent = "Execution failed.";
        } finally {
          compileButton.disabled = false;
          if (!executionVM) {
            setExecutionIndicator(false);
            runButton.disabled = false;
          }
        }
      }

      function isDirty(file) {
        return models.get(file).getValue() !== originalContents.get(file);
      }

      function refreshFileTree() {
        explorer.replaceChildren();
        [...models.keys()].sort().forEach(file => {
          const item = document.createElement("li");
          item.className = "adv-file-tree-item";
          const button = document.createElement("button");
          button.className = "adv-file-entry";
          button.type = "button";
          button.textContent = `${isDirty(file) ? "● " : ""}${file}`;
          button.title = file;
          button.setAttribute("aria-current", file === activeFile ? "page" : "false");
          button.addEventListener("click", () => openFile(file));
          const remove = document.createElement("button");
          remove.className = "adv-file-remove";
          remove.type = "button";
          remove.textContent = "×";
          remove.title = `Delete ${file}`;
          remove.setAttribute("aria-label", `Delete ${file}`);
          remove.addEventListener("click", () => requestDeleteFile(file));
          item.append(button, remove);
          explorer.append(item);
        });
      }

      function refreshTabs() {
        tabsContainer.replaceChildren();
        openFiles.forEach(file => {
          const tab = document.createElement("div");
          tab.className = `adv-editor-tab${file === activeFile ? " is-active" : ""}`;

          const select = document.createElement("button");
          select.className = "adv-editor-tab-select";
          select.type = "button";
          select.textContent = `${file}${isDirty(file) ? " •" : ""}`;
          select.title = file;
          select.setAttribute("role", "tab");
          select.setAttribute("aria-selected", file === activeFile ? "true" : "false");
          select.setAttribute("aria-current", file === activeFile ? "page" : "false");
          select.addEventListener("click", () => openFile(file));

          const close = document.createElement("button");
          close.className = "adv-editor-tab-close";
          close.type = "button";
          close.textContent = "×";
          close.title = `Close ${file}`;
          close.setAttribute("aria-label", `Close ${file}`);
          close.addEventListener("click", () => closeFile(file));

          tab.append(select, close);
          tabsContainer.append(tab);
        });
      }

      function openFile(file) {
        if (!models.has(file)) {
          return;
        }
        if (activeFile && activeFile !== file && editor.getModel()) {
          viewStates.set(activeFile, editor.saveViewState());
        }
        if (!openFiles.includes(file)) {
          openFiles.push(file);
        }
        activeFile = file;
        editor.setModel(models.get(file));
        if (viewStates.has(file)) {
          editor.restoreViewState(viewStates.get(file));
        }
        document.getElementById("adv-editor-active-file").textContent = file;
        status.textContent = "";
        refreshFileTree();
        refreshTabs();
      }

      function closeFile(file) {
        const index = openFiles.indexOf(file);
        if (index === -1) {
          return;
        }
        openFiles.splice(index, 1);
        if (activeFile === file) {
          if (editor.getModel()) {
            viewStates.set(file, editor.saveViewState());
          }
          const nextFile = openFiles[Math.min(index, openFiles.length - 1)];
          activeFile = undefined;
          if (nextFile) {
            openFile(nextFile);
          } else {
            editor.setModel(null);
            document.getElementById("adv-editor-active-file").textContent = "No file open";
          }
        }
        refreshTabs();
      }

      function deleteFile(file) {
        closeFile(file);
        if (activeFile === file) {
          activeFile = undefined;
          editor.setModel(null);
        }
        models.get(file).dispose();
        models.delete(file);
        originalContents.delete(file);
        viewStates.delete(file);
        refreshFileTree();
        status.textContent = `${file} deleted.`;
      }

      function requestDeleteFile(file) {
        pendingDelete = file;
        deleteFileMessage.textContent = `Delete ${file} from this workspace?`;
        deleteFileDialog.showModal();
      }

      function showNewFileForm() {
        newFileForm.hidden = false;
        newFilePath.value = "";
        newFilePath.focus();
      }

      function createModel(file, contents) {
        const uri = monaco.Uri.parse(`file:///adv-playground/${encodeURIComponent(file)}`);
        const language = /\.(adt|advt)$/i.test(file) ? "advt" : "adv";
        const model = monaco.editor.createModel(contents, language, uri);
        models.set(file, model);
      }

      function createFile(event) {
        event.preventDefault();
        const file = newFilePath.value;
        if (!/^[A-Za-z0-9_-][A-Za-z0-9_.-]*$/.test(file)) {
          status.textContent = "Use a file name containing only letters, digits, _, -, and . (for example, helper.adv).";
          newFilePath.focus();
          return;
        }
        if (models.has(file)) {
          openFile(file);
          status.textContent = `${file} is already in the workspace.`;
          newFileForm.hidden = true;
          return;
        }
        createModel(file, "");
        newFileForm.hidden = true;
        openFile(file);
      }

      function resetWorkspace() {
        stopExecution();
        if (editor) {
          editor.setModel(null);
        }
        models.forEach(model => model.dispose());
        models.clear();
        originalContents.clear();
        viewStates.clear();
        openFiles.length = 0;
        Object.entries(initialFiles).forEach(([file, contents]) => {
          originalContents.set(file, contents);
          createModel(file, contents);
        });
        activeFile = undefined;
        openFile("main.adv");
        restoreCompilerPlaceholder();
        status.textContent = "Example workspace restored.";
        fallback.hidden = true;
      }

      const isDarkMode = document.documentElement.classList.contains("dark-mode");
      monaco.editor.setTheme(isDarkMode ? "adv-playground-dark" : "adv-playground-light");
      const darkModeObserver = new MutationObserver(() => {
        monaco.editor.setTheme(
          document.documentElement.classList.contains("dark-mode") ? "adv-playground-dark" : "adv-playground-light"
        );
      });
      darkModeObserver.observe(document.documentElement, { attributes: true, attributeFilter: ["class"] });

      Object.entries(initialFiles).forEach(([file, contents]) => createModel(file, contents));
      editor = monaco.editor.create(container, {
        automaticLayout: true,
        autoIndent: "full",
        bracketPairColorization: { enabled: true },
        cursorBlinking: "smooth",
        fontFamily: 'SFMono-Regular, Menlo, Monaco, Consolas, "Liberation Mono", "Courier New", monospace',
        fontSize: 14,
        formatOnPaste: false,
        insertSpaces: true,
        lineNumbers: "on",
        minimap: { enabled: false },
        padding: { top: 12 },
        parameterHints: { enabled: false },
        quickSuggestions: false,
        scrollBeyondLastLine: false,
        suggestOnTriggerCharacters: false,
        tabSize: 4,
        theme: isDarkMode ? "adv-playground-dark" : "adv-playground-light",
        wordBasedSuggestions: "off",
        wordWrap: "off"
      });
      editor.onDidChangeModelContent(() => {
        refreshFileTree();
        refreshTabs();
      });
      fallback.hidden = true;
      openFile("main.adv");

      document.getElementById("adv-editor-new-file").addEventListener("click", showNewFileForm);
      newFileForm.addEventListener("submit", createFile);
      newFilePath.addEventListener("beforeinput", event => {
        if (event.data && /[\\/]/.test(event.data)) {
          event.preventDefault();
          status.textContent = "File names cannot contain '/' or '\\'.";
        }
      });
      newFilePath.addEventListener("paste", event => {
        if (/[\\/]/.test(event.clipboardData.getData("text"))) {
          event.preventDefault();
          status.textContent = "File names cannot contain '/' or '\\'.";
        }
      });
      newFilePath.addEventListener("keydown", event => {
        if (event.key === "/" || event.key === "\\") {
          event.preventDefault();
          status.textContent = "File names cannot contain '/' or '\\'.";
        } else if (event.key === "Escape") {
          newFileForm.hidden = true;
        }
      });
      deleteFileDialog.querySelector("form").addEventListener("submit", event => {
        event.preventDefault();
        const shouldDelete = event.submitter.value === "delete";
        deleteFileDialog.close();
        if (shouldDelete && pendingDelete) {
          deleteFile(pendingDelete);
        }
        pendingDelete = undefined;
      });
      deleteFileDialog.addEventListener("close", () => {
        pendingDelete = undefined;
      });
      document.getElementById("adv-editor-reset").addEventListener("click", resetWorkspace);
      compileButton.addEventListener("click", compileActiveFile);
      runButton.addEventListener("click", () => {
        if (executionVM) {
          stopExecution();
        } else {
          startExecution();
        }
      });
    }, () => {
      status.textContent = "The code editor failed to load. Check your connection and reload the page.";
    });
  }

  if (document.readyState === "loading") {
    document.addEventListener("DOMContentLoaded", initializeEditor, { once: true });
  } else {
    initializeEditor();
  }
})();
