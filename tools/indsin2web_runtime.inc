// indsin2web_runtime.inc — الجزء الثابت من الصفحة المولَّدة: CSS الأساسي + runtime صغير (بلا اعتماديات).
// يُضمَّن في indsin2web.cpp. أي خاصية يضيفها المترجم إلى kProps يجب أن يقابلها مدخل في الجدول P أدناه
// (يتحقق منه tests/indsin2web/run.sh).

const char* kBaseCss = R"CSS(
*,*::before,*::after{box-sizing:border-box}
:root{--in-primary:#6C5CE7;--in-secondary:#8E8AA8;--in-success:#2EB872;--in-danger:#D14545;--in-warning:#E5A100;--in-info:#2F7DC4;
--in-neutral:#8B899C;--in-surface:#FFFFFF;--in-background:#F5F5FA;--in-text:#1E1E2E;--in-text_muted:#6B6A7A;--in-border:#D9D8E3}
:root{color-scheme:light dark}
@media(prefers-color-scheme:dark){:root:not([data-theme=light]){--in-surface:#1E1E2E;--in-background:#121220;--in-text:#F2F2FA;--in-text_muted:#A9A8BA;--in-border:#3A3A52}}
:root[data-theme=dark]{color-scheme:dark;--in-surface:#1E1E2E;--in-background:#121220;--in-text:#F2F2FA;--in-text_muted:#A9A8BA;--in-border:#3A3A52}
:root[data-theme=light]{color-scheme:light}
html,body{margin:0}
body{font-family:system-ui,-apple-system,"Segoe UI",Tahoma,"Noto Sans Arabic",sans-serif;background:var(--in-background);color:var(--in-text);line-height:1.4}
[hidden]{display:none!important}
.in-screen{min-height:100vh}
.in-col,.in-row,.in-box,.in-card,.in-stack,.in-scaffold,.in-header,.in-topbar,.in-bottombar,.in-drawer,.in-menu,.in-list,.in-banner,.in-tabs,.in-dialog,.in-splash{display:flex}
.in-col,.in-box,.in-card,.in-scaffold,.in-drawer,.in-menu,.in-list,.in-dialog,.in-tabs{flex-direction:column;align-items:flex-start}
.in-screen>.in-col,.in-screen>.in-box{align-items:stretch}
.in-row,.in-header,.in-topbar,.in-bottombar,.in-banner{flex-direction:row;align-items:flex-start}
.in-stack{position:relative;display:grid}.in-stack>*{grid-area:1/1}
.in-grid{display:grid;gap:0}.in-wrap{display:flex;flex-wrap:wrap}
.in-card{background:var(--in-surface);border-radius:12px;padding:12px}
.in-list{list-style:none;margin:0;padding:0}
.in-text,.in-link{margin:0}
h1.in-text,h2.in-text,h3.in-text{margin:0}
.in-button,.in-menuitem,.in-tabitem{font:inherit;cursor:pointer;border:0;border-radius:8px;min-height:44px;padding:0 16px;background:var(--in-primary);color:var(--in-on-primary,#fff)}
.in-button:disabled{opacity:.5;cursor:not-allowed}
.in-menuitem,.in-tabitem{background:transparent;color:inherit;text-align:start}
.in-input{font:inherit;padding:10px 12px;border:1px solid var(--in-border);border-radius:8px;background:var(--in-surface);color:inherit}
.in-divider{border:0;border-top:1px solid var(--in-border);width:100%;margin:0}
.in-image{max-width:100%}
.in-progress{width:100%;accent-color:var(--in-primary)}
.in-badge,.in-tag{display:inline-block;padding:2px 8px;border-radius:999px;background:var(--in-primary);color:var(--in-on-primary,#fff);font-size:12px}
.in-avatar{width:40px;height:40px;border-radius:50%;background:var(--in-secondary);display:inline-flex;align-items:center;justify-content:center;color:#fff}
.in-spacer{flex:1}
.in-dialog{position:fixed;inset:0;margin:auto;max-width:90vw;max-height:90vh;height:fit-content;width:fit-content;background:var(--in-surface);padding:24px;border-radius:12px;box-shadow:0 24px 48px rgba(0,0,0,.3)}
.in-webview{border:0;width:100%}
.in-switch{appearance:none;width:44px;height:26px;border-radius:13px;background:var(--in-border);position:relative;cursor:pointer;transition:background .15s}
.in-switch::after{content:"";position:absolute;top:3px;inset-inline-start:3px;width:20px;height:20px;border-radius:50%;background:#fff;transition:transform .15s}
.in-switch:checked{background:var(--in-primary)}.in-switch:checked::after{transform:translateX(18px)}
[dir=rtl] .in-switch:checked::after{transform:translateX(-18px)}

/* ===== Pro layer: حالات، حركة، مكوّنات إضافية ===== */
:focus-visible{outline:2px solid var(--in-primary);outline-offset:2px}
::selection{background:color-mix(in srgb,var(--in-primary) 30%,transparent)}
.in-hbg:hover{background:var(--h-bg)!important}.in-hco:hover{color:var(--h-color)!important}
.in-hsc:hover{scale:var(--h-scale)!important}.in-hop:hover{opacity:var(--h-opacity)!important}
.in-hsh:hover{box-shadow:var(--h-shadow)!important}.in-hlf:hover{translate:0 var(--h-lift)!important}
.in-asc:active{scale:var(--a-scale)!important}.in-fr:focus-visible{outline:2px solid var(--fr,var(--in-primary))!important;outline-offset:2px}
.in-snap>*{scroll-snap-align:start;flex:0 0 auto}
@keyframes in-fadeIn{from{opacity:0}to{opacity:1}}
@keyframes in-slideUp{from{opacity:0;transform:translateY(16px)}to{opacity:1;transform:none}}
@keyframes in-slideDown{from{opacity:0;transform:translateY(-16px)}to{opacity:1;transform:none}}
@keyframes in-slideLeft{from{opacity:0;transform:translateX(16px)}to{opacity:1;transform:none}}
@keyframes in-slideRight{from{opacity:0;transform:translateX(-16px)}to{opacity:1;transform:none}}
@keyframes in-scaleIn{from{opacity:0;transform:scale(.9)}to{opacity:1;transform:none}}
@keyframes in-pulse{0%,100%{transform:scale(1)}50%{transform:scale(1.06)}}
@keyframes in-shake{0%,100%{transform:none}20%,60%{transform:translateX(-6px)}40%,80%{transform:translateX(6px)}}
@keyframes in-bounce{0%,100%{transform:none}40%{transform:translateY(-12px)}60%{transform:translateY(-6px)}}
@keyframes in-spin{to{transform:rotate(360deg)}}
@keyframes in-float{0%,100%{transform:translateY(0)}50%{transform:translateY(-8px)}}
@keyframes in-blink{0%,100%{opacity:1}50%{opacity:.25}}
@keyframes in-shimmer{from{background-position:200% 0}to{background-position:-200% 0}}
.in-skeleton{min-height:16px;width:100%;border-radius:8px;background:linear-gradient(90deg,var(--in-border) 25%,color-mix(in srgb,var(--in-border) 40%,var(--in-surface)) 50%,var(--in-border) 75%);background-size:200% 100%;animation:in-shimmer 1.4s linear infinite}
.in-spinner{width:24px;height:24px;border-radius:50%;border:3px solid var(--in-border);border-top-color:var(--in-primary);animation:in-spin .8s linear infinite}
.in-tooltip{display:inline-block;padding:4px 8px;border-radius:6px;background:var(--in-text);color:var(--in-background);font-size:12px}
.in-icon{display:inline-block}
.in-table{display:flex;flex-direction:column;width:100%;border:1px solid var(--in-border);border-radius:8px;overflow:hidden}
.in-tablerow{display:flex}.in-tablerow>*{flex:1;padding:8px 12px;margin:0}
.in-tablerow+.in-tablerow{border-top:1px solid var(--in-border)}
.in-tablerow[data-variant=header]{font-weight:600;background:color-mix(in srgb,var(--in-text) 6%,transparent)}
.in-tabs{flex-direction:row;align-items:stretch;border-bottom:1px solid var(--in-border)}
.in-tabitem{border-radius:0;min-height:40px;border-bottom:2px solid transparent}
.in-tabitem[aria-selected=true]{border-bottom-color:var(--in-primary);color:var(--in-primary);font-weight:600}
.in-menuitem[aria-current=true]{color:var(--in-primary);font-weight:600}
.in-accordion{width:100%;border:1px solid var(--in-border);border-radius:10px;padding:0;background:var(--in-surface)}
.in-accordion>.in-summary{cursor:pointer;padding:12px 16px;font-weight:600;list-style:none;display:flex;justify-content:space-between;align-items:center}
.in-accordion>.in-summary::-webkit-details-marker{display:none}
.in-accordion>.in-summary::after{content:"\25BE";transition:transform .15s}.in-accordion[open]>.in-summary::after{transform:rotate(180deg)}
.in-accordion>*:not(summary){margin:0 16px 12px}
.in-stat{display:flex}.in-section,.in-main,.in-article,.in-sidebar,.in-footer,.in-nav,.in-form,.in-hero,.in-empty,.in-center,.in-container,.in-timeline,.in-carousel,.in-sheet,.in-fab{display:flex}
.in-section,.in-main,.in-article,.in-sidebar,.in-form,.in-timeline,.in-container{flex-direction:column;align-items:flex-start}
.in-footer,.in-nav,.in-carousel{flex-direction:row;align-items:flex-start}
.in-container{width:100%;max-width:1200px;margin-inline:auto;padding-inline:16px}
.in-center{align-items:center;justify-content:center;flex-direction:column;text-align:center}
.in-hero{flex-direction:column;align-items:center;justify-content:center;text-align:center;padding:64px 24px;gap:16px}
.in-empty{flex-direction:column;align-items:center;text-align:center;padding:32px;gap:8px;color:var(--in-text_muted)}
.in-sidebar{width:260px;flex:0 0 auto;padding:16px;border-inline-end:1px solid var(--in-border);background:var(--in-surface)}
.in-carousel{overflow-x:auto;scroll-snap-type:x mandatory;gap:12px;width:100%}.in-carousel>*{flex:0 0 auto;scroll-snap-align:start}
.in-timeline{border-inline-start:2px solid var(--in-border);padding-inline-start:16px;gap:16px;margin:0}
.in-timeline{list-style:none}.in-timelineitem{position:relative;list-style:none}.in-timelineitem::before{content:"";position:absolute;inset-inline-start:-22px;top:7px;width:10px;height:10px;border-radius:50%;background:var(--in-primary)}
.in-code{font-family:ui-monospace,SFMono-Regular,Menlo,Consolas,monospace;font-size:13px;background:color-mix(in srgb,var(--in-text) 8%,transparent);padding:2px 6px;border-radius:4px}
pre.in-code{padding:12px 16px;border-radius:8px;overflow:auto;width:100%;margin:0}
.in-quote{margin:0;padding:4px 16px;border-inline-start:4px solid var(--in-primary);color:var(--in-text_muted);font-style:italic}
.in-sheet{position:fixed;inset-inline:0;bottom:0;flex-direction:column;align-items:stretch;max-height:85vh;overflow:auto;background:var(--in-surface);padding:20px 24px 28px;border-radius:20px 20px 0 0;box-shadow:0 -12px 32px rgba(0,0,0,.25);z-index:500}
.in-fab{position:fixed;inset-inline-end:20px;bottom:20px;width:56px;height:56px;border-radius:50%;align-items:center;justify-content:center;padding:0;box-shadow:0 8px 20px rgba(0,0,0,.3);z-index:400}
.in-meter{width:100%}.in-label{font-size:13px;font-weight:500}
.in-rating{display:inline-flex;gap:2px}.in-star{background:none;border:0;padding:0 2px;font-size:22px;line-height:1;cursor:pointer;color:var(--in-border)}
.in-star.on{color:#F5B301}.in-rating[data-readonly=true] .in-star{cursor:default;pointer-events:none}
.in-steps{display:flex;list-style:none;margin:0;padding:0;gap:8px;counter-reset:s;width:100%}
.in-steps>li{flex:1;display:flex;flex-direction:column;align-items:center;gap:6px;font-size:13px;color:var(--in-text_muted);counter-increment:s;position:relative}
.in-steps>li::before{content:counter(s);width:28px;height:28px;border-radius:50%;display:flex;align-items:center;justify-content:center;background:var(--in-border);color:var(--in-text);font-weight:600}
.in-steps>li[data-state=done]::before{content:"\2713";background:var(--in-success);color:#fff}
.in-steps>li[data-state=current]{color:var(--in-text);font-weight:600}.in-steps>li[data-state=current]::before{background:var(--in-primary);color:var(--in-on-primary,#fff)}
.in-breadcrumb{display:flex;flex-wrap:wrap;gap:6px;align-items:center;font-size:14px}.in-breadcrumb .sep{color:var(--in-text_muted)}
.in-breadcrumb [aria-current=page]{font-weight:600}
.in-pagination{display:flex;gap:4px;flex-wrap:wrap}
.in-pagination button{min-width:36px;height:36px;border:1px solid var(--in-border);border-radius:8px;background:var(--in-surface);color:inherit;font:inherit;cursor:pointer}
.in-pagination button[aria-current=page]{background:var(--in-primary);color:var(--in-on-primary,#fff);border-color:var(--in-primary)}
.in-pagination button:disabled{opacity:.4;cursor:not-allowed}
.in-toasts{position:fixed;inset-inline:0;bottom:16px;display:flex;flex-direction:column;align-items:center;gap:8px;pointer-events:none;z-index:1000}
.in-toast{background:var(--in-text);color:var(--in-background);padding:10px 16px;border-radius:10px;box-shadow:0 8px 24px rgba(0,0,0,.3);animation:in-slideUp .25s ease both;max-width:90vw}
.in-sr{position:absolute;width:1px;height:1px;overflow:hidden;clip:rect(0 0 0 0);white-space:nowrap}
@media print{.in-fab,.in-toasts,.in-sheet{display:none!important}}

/* ===== Pro 2: tooltip، كشف عند التمرير، رسوم، جداول، مسارات ===== */
:where(.in-tip){position:relative}
.in-tip:hover::after,.in-tip:focus-visible::after{content:attr(data-tip);position:absolute;bottom:calc(100% + 8px);left:50%;transform:translateX(-50%);background:var(--in-text);color:var(--in-background);padding:4px 10px;border-radius:6px;font-size:12px;font-weight:500;line-height:1.4;white-space:nowrap;pointer-events:none;z-index:900;box-shadow:0 4px 12px rgba(0,0,0,.25)}
.in-tip[data-tip-pos=bottom]:hover::after,.in-tip[data-tip-pos=bottom]:focus-visible::after{bottom:auto;top:calc(100% + 8px)}
.in-hbd:hover{border-color:var(--h-bd)!important}.in-fbg:focus,.in-fbg:focus-within{background:var(--f-bg)!important}.in-fbd:focus,.in-fbd:focus-within{border-color:var(--f-bd)!important}
.in-scrim{box-shadow:0 0 0 100vmax rgba(0,0,0,.5),0 24px 48px rgba(0,0,0,.3)!important}
/* ---- Fx Media ---- */
.in-mscrim{position:relative;isolation:isolate}.in-mscrim::after{content:"";position:absolute;inset:0;background:var(--in-mscrim);pointer-events:none;z-index:0}
.in-mscrim>*{position:relative;z-index:1}.in-mscrim>img,.in-mscrim>video,.in-mscrim>.in-image,.in-mscrim>.in-video{z-index:-1}
@keyframes in-kenburns{from{transform:scale(1) translate(0,0)}to{transform:scale(1.14) translate(-2.5%,-2%)}}[data-anim=kenburns]{will-change:transform}
.in-compare{position:relative;display:block;width:100%;aspect-ratio:16/9;overflow:hidden;border-radius:12px;touch-action:pan-y;user-select:none;-webkit-user-select:none;cursor:ew-resize;--cmp:50%;direction:ltr;background:var(--in-surface)}
.in-cmp-img{position:absolute;inset:0;width:100%;height:100%;object-fit:cover;pointer-events:none}.in-cmp-top{clip-path:inset(0 calc(100% - var(--cmp)) 0 0)}
.in-cmp-handle{position:absolute;top:0;bottom:0;left:var(--cmp);width:2px;margin-left:-1px;background:#fff;box-shadow:0 0 0 1px rgba(0,0,0,.25);outline:none}
.in-cmp-knob{position:absolute;top:50%;left:50%;width:40px;height:40px;margin:-20px 0 0 -20px;border-radius:50%;background:#fff;color:#222;display:flex;align-items:center;justify-content:center;font-size:18px;box-shadow:0 2px 10px rgba(0,0,0,.35);transition:transform .15s}
.in-cmp-handle:focus-visible .in-cmp-knob{outline:3px solid var(--in-primary);outline-offset:2px}.in-compare:active .in-cmp-knob{transform:scale(1.1)}
.in-cmp-lab{position:absolute;top:10px;padding:3px 10px;border-radius:999px;font-size:12px;font-weight:600;color:#fff;background:rgba(0,0,0,.5);-webkit-backdrop-filter:blur(6px);backdrop-filter:blur(6px);pointer-events:none}.in-cmp-lab-b{left:10px}.in-cmp-lab-a{right:10px}
.in-lb{position:fixed;inset:0;z-index:2147483000;display:flex;align-items:center;justify-content:center;background:rgba(8,8,12,.92);animation:in-fadeIn .18s ease both}
.in-lb-img{max-width:92vw;max-height:84vh;object-fit:contain;border-radius:6px;transition:transform .2s ease;cursor:zoom-in;user-select:none;-webkit-user-drag:none}.in-lb-img.is-zoom{transform:scale(2);cursor:zoom-out}
.in-lb-cap{position:absolute;left:0;right:0;bottom:0;padding:14px 64px;text-align:center;color:#fff;font-size:14px;background:linear-gradient(to top,rgba(0,0,0,.6),transparent)}.in-lb-cap:empty{display:none}
.in-lb-count{position:absolute;top:20px;left:16px;color:rgba(255,255,255,.8);font-size:13px;font-variant-numeric:tabular-nums}
.in-lb-btn{position:absolute;width:44px;height:44px;border:0;border-radius:50%;background:rgba(255,255,255,.14);color:#fff;font-size:26px;line-height:1;cursor:pointer;display:flex;align-items:center;justify-content:center;-webkit-backdrop-filter:blur(6px);backdrop-filter:blur(6px)}
.in-lb-btn:hover{background:rgba(255,255,255,.26)}.in-lb-btn:focus-visible{outline:3px solid #fff;outline-offset:2px}.in-lb-btn[hidden]{display:none}
.in-lb-x{top:12px;right:12px}.in-lb-l{left:12px;top:50%;margin-top:-22px}.in-lb-r{right:12px;top:50%;margin-top:-22px}.in-lb-lock{overflow:hidden}
.in-ss{position:relative;display:block;width:100%;aspect-ratio:16/9;overflow:hidden;border-radius:14px;background:var(--in-border);outline:none}.in-ss:focus-visible{outline:3px solid var(--in-primary);outline-offset:2px}
.in-ss-slide{position:absolute;inset:0;margin:0;opacity:0;transition:opacity .7s ease;pointer-events:none}.in-ss-slide.is-active{opacity:1;pointer-events:auto}.in-ss-slide img{width:100%;height:100%;object-fit:cover;display:block}
.in-ss-cap{position:absolute;left:0;right:0;bottom:0;padding:28px 16px 30px;color:#fff;font-size:14px;background:linear-gradient(to top,rgba(0,0,0,.6),transparent)}
.in-ss-btn{position:absolute;top:50%;margin-top:-20px;width:40px;height:40px;border:0;border-radius:50%;background:rgba(0,0,0,.4);color:#fff;font-size:22px;cursor:pointer;opacity:0;transition:opacity .2s;display:flex;align-items:center;justify-content:center;z-index:2}.in-ss:hover .in-ss-btn,.in-ss:focus-within .in-ss-btn{opacity:1}@media (hover:none){.in-ss-btn{opacity:.85}}
.in-ss-prev{left:10px}.in-ss-next{right:10px}.in-ss-dots{position:absolute;left:0;right:0;bottom:8px;display:flex;justify-content:center;gap:6px;z-index:2}
.in-ss-dot{width:8px;height:8px;padding:0;border:0;border-radius:999px;background:rgba(255,255,255,.55);cursor:pointer;transition:width .25s,background .25s}.in-ss-dot[aria-current=true]{background:#fff;width:20px}
@keyframes in-ss-zoom{from{transform:scale(1)}to{transform:scale(1.08)}}.in-ss-zoom .is-active img{animation:in-ss-zoom 6s ease-out both}@media (prefers-reduced-motion:reduce){.in-ss-slide{transition:none}.in-ss-zoom .is-active img{animation:none}}
.in-shim{background:linear-gradient(90deg,var(--in-border) 25%,color-mix(in srgb,var(--in-border) 40%,var(--in-surface)) 50%,var(--in-border) 75%);background-size:200% 100%;animation:in-shimmer 1.4s linear infinite;opacity:.65}
@keyframes in-reveal{from{opacity:0}to{opacity:1}}.is-in{animation:in-reveal .4s ease both}@media (prefers-reduced-motion:reduce){.in-shim{animation:none}.is-in{animation:none}}

.in-gallery{display:grid;grid-template-columns:repeat(auto-fill,minmax(var(--gmin,140px),1fr));gap:8px;width:100%}
.in-gallery img{width:100%;aspect-ratio:var(--gar,1/1);object-fit:cover;border-radius:12px;cursor:zoom-in;transition:transform .2s ease,filter .2s ease}.in-gallery img:hover{transform:scale(1.03)}.in-gallery img:focus-visible{outline:3px solid var(--in-primary);outline-offset:2px}
.in-audioplayer{display:flex;flex-direction:column;gap:10px;padding:12px 14px;border:1px solid var(--in-border);border-radius:14px;background:var(--in-surface);max-width:100%}
.in-au-top{display:flex;align-items:center;gap:12px;min-width:0}.in-au-cover{width:56px;height:56px;border-radius:10px;object-fit:cover;flex:none}.in-au-cover[hidden]{display:none}
.in-au-meta{display:flex;flex-direction:column;min-width:0}.in-au-title{font-size:15px;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}.in-au-artist{font-size:12px;color:var(--in-text-muted,#8B899C)}
.in-au-bar{display:flex;align-items:center;gap:8px}.in-au-btn{border:0;background:transparent;color:inherit;cursor:pointer;border-radius:999px;min-width:36px;height:36px;font-size:12px;font-weight:600;flex:none}.in-au-btn:hover{background:var(--in-border)}.in-au-btn:focus-visible{outline:3px solid var(--in-primary)}
.in-au-play{width:42px;height:42px;font-size:16px;background:var(--in-primary);color:#fff}.in-au-play:hover{background:var(--in-primary);filter:brightness(1.1)}
.in-au-seek{flex:1;min-width:60px;height:6px;border-radius:999px;appearance:none;-webkit-appearance:none;cursor:pointer;background:linear-gradient(to right,var(--in-primary) var(--pct,0%),var(--in-border) var(--pct,0%))}
.in-au-seek::-webkit-slider-thumb{-webkit-appearance:none;width:14px;height:14px;border-radius:50%;background:var(--in-primary);border:2px solid #fff;box-shadow:0 1px 4px rgba(0,0,0,.3)}.in-au-seek::-moz-range-thumb{width:12px;height:12px;border-radius:50%;background:var(--in-primary);border:2px solid #fff}
.in-au-time{font-size:12px;font-variant-numeric:tabular-nums;color:var(--in-text-muted,#8B899C);flex:none}.in-au-err{font-size:12px;color:var(--in-danger)}.in-au-err[hidden]{display:none}.in-audioplayer.is-playing{border-color:var(--in-primary)}
@media (max-width:420px){.in-au-skip{display:none}}
.in-lb-dl{top:12px;right:64px;text-decoration:none;font-size:20px}.in-lb-img.is-zoom{transform:translate(var(--tx,0),var(--ty,0)) scale(2);cursor:grab}.in-lb-img.is-drag{cursor:grabbing;transition:none}

.in-linkcard{position:relative;display:flex;align-items:stretch;border:1px solid var(--in-border);border-radius:14px;background:var(--in-surface);overflow:hidden;max-width:100%}
.in-lc-main{display:flex;flex:1;min-width:0;gap:0;color:inherit;text-decoration:none;align-items:stretch}.in-lc-main:hover .in-lc-title{text-decoration:underline}.in-lc-main:focus-visible{outline:3px solid var(--in-primary);outline-offset:-3px}
.in-lc-media{position:relative;flex:0 0 38%;max-width:220px;min-height:96px;background:var(--in-border);display:block}.in-lc-img,.in-lc-frame{position:absolute;inset:0;width:100%;height:100%;object-fit:cover;border:0}
.in-linkcard:has(.in-lc-frame){flex-direction:column}.in-linkcard:has(.in-lc-frame) .in-lc-media{flex:none;max-width:none;aspect-ratio:16/9}
.in-lc-play{position:absolute;top:50%;left:50%;width:40px;height:40px;margin:-20px 0 0 -20px;border-radius:50%;background:rgba(0,0,0,.6);color:#fff;display:flex;align-items:center;justify-content:center;font-size:16px;pointer-events:none}
.in-lc-body{display:flex;flex-direction:column;gap:4px;padding:12px 14px;min-width:0;flex:1}.in-lc-site{font-size:12px;color:var(--in-text-muted,#8B899C);overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.in-lc-title{font-size:15px;line-height:1.35;display:-webkit-box;-webkit-line-clamp:2;-webkit-box-orient:vertical;overflow:hidden}.in-lc-desc{font-size:13px;line-height:1.45;color:var(--in-text-muted,#8B899C);display:-webkit-box;-webkit-line-clamp:2;-webkit-box-orient:vertical;overflow:hidden}
.in-lc-act{align-self:flex-start;margin:8px;width:34px;height:34px;border:0;border-radius:50%;background:transparent;color:inherit;font-size:17px;cursor:pointer;flex:none}.in-lc-act:hover{background:var(--in-border)}.in-lc-act:focus-visible{outline:3px solid var(--in-primary)}
@media (max-width:420px){.in-linkcard:not(:has(.in-lc-frame)) .in-lc-media{flex-basis:34%}}
@media (prefers-reduced-motion:reduce){[data-anim=kenburns]{animation:none!important}.in-lb,.in-lb-img{animation:none;transition:none}}

.in-stat{display:flex;flex-direction:column;gap:2px;padding:16px 20px;background:var(--in-surface);border:1px solid var(--in-border);border-radius:14px;min-width:150px}
.in-stat .sl{font-size:13px;color:var(--in-text_muted)}.in-stat .sv{font-size:30px;font-weight:700;line-height:1.2}
.in-stat .sd{font-size:13px;font-weight:600}.in-stat .sd.up{color:var(--in-success)}.in-stat .sd.down{color:var(--in-error)}
.in-progressring{--p:0;width:84px;height:84px;border-radius:50%;background:conic-gradient(var(--in-primary) calc(var(--p)*1%),var(--in-border) 0);display:grid;place-items:center;position:relative;font-weight:700;flex:0 0 auto}
.in-progressring::before{content:"";position:absolute;inset:9px;border-radius:50%;background:var(--in-surface)}.in-progressring span{position:relative;font-size:16px}
.in-sparkline{display:inline-block;width:120px;height:32px}.in-sparkline svg,.in-barchart svg{width:100%;height:100%;display:block;overflow:visible}
.in-barchart{width:100%;height:180px;display:flex;flex-direction:column}.in-barchart .bc-plot{position:relative;flex:1;min-height:0;margin-top:14px}.in-barchart .bc-plot svg{position:absolute;inset:0}.in-barchart .bc-val{position:absolute;transform:translateX(-50%);font-size:12px;color:var(--in-text)}.in-barchart .bc-labels{display:flex;font-size:12px;color:var(--in-text_muted);margin-top:4px}.in-barchart .bc-labels span{flex:1;text-align:center}
.in-donut{width:120px;height:120px;border-radius:50%;position:relative;flex:0 0 auto}.in-donut::before{content:"";position:absolute;inset:22%;border-radius:50%;background:var(--in-surface)}
.in-legend{display:flex;flex-wrap:wrap;gap:6px 14px;font-size:12px;color:var(--in-text_muted);margin-top:8px}.in-legend i{display:inline-block;width:10px;height:10px;border-radius:3px;margin-inline-end:6px}
.in-datatable{width:100%;overflow:auto;border:1px solid var(--in-border);border-radius:12px;background:var(--in-surface)}
.in-datatable table{width:100%;border-collapse:collapse;font-size:14px}.in-datatable th,.in-datatable td{padding:10px 14px;text-align:start;border-bottom:1px solid var(--in-border)}
.in-datatable th{font-weight:600;cursor:pointer;user-select:none;white-space:nowrap;background:color-mix(in srgb,var(--in-text) 5%,transparent)}
.in-datatable th[aria-sort=ascending]::after{content:" \25B2";font-size:10px}.in-datatable th[aria-sort=descending]::after{content:" \25BC";font-size:10px}
.in-datatable tbody tr:hover{background:color-mix(in srgb,var(--in-primary) 7%,transparent)}.in-datatable tbody tr:last-child td{border-bottom:0}
.in-datatable .dt-foot{display:flex;justify-content:space-between;align-items:center;padding:8px 14px;font-size:13px;color:var(--in-text_muted)}.in-datatable .dt-foot button{margin-inline-start:6px;padding:4px 10px;border:1px solid var(--in-border);border-radius:6px;background:var(--in-surface);color:inherit;cursor:pointer}
.in-datatable .dt-foot button:disabled{opacity:.4;cursor:not-allowed}.in-datatable .dt-empty{padding:24px;text-align:center;color:var(--in-text_muted)}
.in-dropdown{position:relative;display:inline-block}.in-dropdown>summary{list-style:none;cursor:pointer;padding:8px 14px;border:1px solid var(--in-border);border-radius:8px;background:var(--in-surface)}
.in-dropdown>summary::-webkit-details-marker{display:none}.in-dropdown>summary::after{content:" \25BE"}
.in-dropdown>.in-dd-panel{white-space:nowrap;position:absolute;top:calc(100% + 6px);inset-inline-start:0;min-width:100%;background:var(--in-surface);border:1px solid var(--in-border);border-radius:10px;padding:6px;box-shadow:0 12px 28px rgba(0,0,0,.2);z-index:600;display:flex;flex-direction:column;align-items:stretch;gap:2px}
.in-marquee{display:flex;overflow:hidden;width:100%}.in-marquee-track{display:flex;flex:0 0 auto;gap:32px;padding-inline-end:32px;animation:in-marq var(--mq,20s) linear infinite}
.in-marquee:hover .in-marquee-track{animation-play-state:paused}@keyframes in-marq{to{transform:translateX(-100%)}}[dir=rtl] .in-marquee-track{animation-direction:reverse}
@media(prefers-reduced-motion:reduce){*{transition:none!important;animation:none!important}}
)CSS";

const char* kRuntimeJs = R"JS(
const IN = (() => {
  const $ = id => document.getElementById(id);
  const ROLES = new Set(["primary","secondary","success","danger","warning","info","neutral","surface","background","text","text_muted","border"]);
  const SP = {compact:8, normal:12, comfortable:16, spacious:24}, RAD = {sharp:0, soft:6, round:12, pill:9999};
  const FS = {caption:[12,400], body:[14,400], label:[13,500], subtitle:[16,500], title:[20,600], heading:[28,700], code:[13,400]};
  const ELEV = [[0,0,0,0],[2,1,0,.12],[4,2,0,.14],[8,4,0,.16],[16,8,1,.18],[24,12,2,.22]];
  const ELEVN = {none:0, xs:1, sm:2, md:3, lg:4, xl:5};
  const AL = {left:"flex-start", start:"flex-start", top:"flex-start", center:"center", middle:"center", right:"flex-end", end:"flex-end", bottom:"flex-end", stretch:"stretch"};
  const JU = {start:"flex-start", left:"flex-start", top:"flex-start", center:"center", end:"flex-end", right:"flex-end", bottom:"flex-end",
              space_between:"space-between", between:"space-between", space_around:"space-around", around:"space-around", space_evenly:"space-evenly", evenly:"space-evenly"};
  const num = v => typeof v === "number" ? v : parseFloat(v);
  const px = v => (typeof v === "number" || /^-?\d+(\.\d+)?$/.test(String(v))) ? v + "px" : String(v);
  const sp = v => SP[v] !== undefined ? SP[v] + "px" : px(v);
  const len = v => v === "half" ? "50%" : v === "full" || v === "fill" ? "100%" : px(v);
  // دوال اللون (مطابقة للمحرّك الأصلي) تُحوَّل إلى CSS حيّ فتتبع تبديل الثيم.
  const splitTop = v => { const a = []; let d = 0, cur = ""; for (const ch of v) { if (ch === "(") d++; if (ch === ")") d--; if (ch === "," && d === 0) { a.push(cur.trim()); cur = ""; } else cur += ch; } a.push(cur.trim()); return a; };
  const pct = x => { let n = parseFloat(x); if (!/%\s*$/.test(x) && n <= 1) n *= 100; return Math.min(100, Math.max(0, n)); };
  const col = v => { v = String(v).trim(); if (ROLES.has(v)) return "var(--in-" + v + ")";
    const m = /^(lighten|darken|alpha|mix|saturate|desaturate|contrast)\((.*)\)$/.exec(v); if (!m) return v;
    const f = m[1], a = splitTop(m[2]), c = col(a[0]);
    if (f === "contrast") return "oklch(from " + c + " clamp(0, (0.57 - l) * 1000, 1) 0 0)";
    if (f === "mix") return "color-mix(in srgb, " + col(a[1]) + " " + pct(a[2]) + "%, " + c + ")";
    const p = pct(a[1]);
    if (f === "alpha") return "color-mix(in srgb, " + c + " " + p + "%, transparent)";
    if (f === "saturate" || f === "desaturate") return "hsl(from " + c + " h calc(s " + (f === "saturate" ? "+ " : "- ") + p + ") l)";
    return "color-mix(in srgb, " + (f === "lighten" ? "white " : "black ") + p + "%, " + c + ")"; };
  // مواصفة تدرّج المحرّك: "c1,c2[,angle]" (الفواصل داخل rgb()/hsl() محترمة) وإلا لون عادي
  const bgCss = v => { v = String(v); if (!v.includes(",") && !/gradient\(/.test(v)) return col(v); if (/gradient\(/.test(v)) return v;
    const parts = []; let d = 0, cur = ""; for (const ch of v) { if (ch === "(") d++; if (ch === ")") d--; if (ch === "," && d === 0) { parts.push(cur.trim()); cur = ""; } else cur += ch; } parts.push(cur.trim());
    let ang = 180; if (parts.length > 2 && /^-?\d+(\.\d+)?$/.test(parts[parts.length - 1])) ang = parseFloat(parts.pop());
    return parts.length < 2 ? col(parts[0]) : "linear-gradient(" + ang + "deg," + parts.map(col).join(",") + ")"; };
  // خلفية مركّبة: لون/تدرّج + شفافية الخلفية فقط (bg_opacity) + نقش (pattern) — تُعاد كتابتها عند تغيّر أي جزء
  const paintBg = el => { const s = el._bg || {}; let base = s.bg;
    if (base && s.o != null && !/gradient\(/.test(base)) base = "color-mix(in srgb," + base + " " + s.o + "%,transparent)";
    let pat = ""; if (s.pat) { const c = s.pc || "color-mix(in srgb,var(--in-text) 25%,transparent)", z = s.ps || 12, h = z / 2;
      pat = ({ stripes: "repeating-linear-gradient(45deg," + c + " 0 " + h + "px,transparent " + h + "px " + z + "px)", vstripes: "repeating-linear-gradient(90deg," + c + " 0 " + h + "px,transparent " + h + "px " + z + "px)",
        dots: "radial-gradient(circle," + c + " 20%,transparent 22%) 0 0/" + z + "px " + z + "px", grid: "linear-gradient(" + c + " 1px,transparent 1px) 0 0/" + z + "px " + z + "px,linear-gradient(90deg," + c + " 1px,transparent 1px) 0 0/" + z + "px " + z + "px",
        checker: "conic-gradient(" + c + " 25%,transparent 0 50%," + c + " 0 75%,transparent 0) 0 0/" + z + "px " + z + "px" })[s.pat] || ""; }
    if (pat || base) setS(el, "background", (pat ? pat + (base ? "," : "") : "") + (base || "")); };
  const bgSet = (el, k, v) => { (el._bg || (el._bg = {}))[k] = v; paintBg(el); };
  const setBg = (el, v) => bgSet(el, "bg", bgCss(v));
  const truthy = v => v === true || v === "true" || (v !== false && v !== "false" && v !== null && v !== undefined && v !== 0 && v !== "");
  const kind = el => (el.className.match(/\bin-([a-z]+)/) || [])[1] || "";
  const isField = k => k === "input" || k === "checkbox" || k === "switch" || k === "slider" || k === "radio";
  const setS = (el, p, v) => { el.style.setProperty(p, v); };
  const box = (el, a, b) => { const k = kind(el); return (k === "col" || k === "row" || k === "box" || k === "card" || k === "stack" || k === "scaffold"); };
  // ثلاثية (الجانب) لخصائص padding/margin
  // حشو/هامش: الجهة تغلب المحور والمحور يغلب القيمة العامة، مهما كان ترتيب الربط (كالمحرّك الأصلي).
  const spacing = (name, key) => (el, v) => {
    const m = ((el._sp || (el._sp = {}))[name] || (el._sp[name] = {})); m[key] = v;
    for (const [s, axis] of [["left", "x"], ["right", "x"], ["top", "y"], ["bottom", "y"]]) {
      const val = m[s] ?? m[axis] ?? m.all; if (val !== undefined) setS(el, name + "-" + s, sp(val)); }
  };

  // ---- مكوّنات مركّبة تُبنى بالـ DOM الآمن (بلا innerHTML) ----
  const mk = (tag, cls, txt) => { const n = document.createElement(tag); if (cls) n.className = cls; if (txt != null) n.textContent = txt; return n; };
  function renderRating(el) {
    const max = Math.max(1, Math.min(10, Math.trunc(Number(el.dataset.max) || 5))), val = Number(el.dataset.val) || 0;
    el.replaceChildren(); el.setAttribute("role", "radiogroup"); el.setAttribute("aria-label", val + " / " + max);
    for (let i = 1; i <= max; i++) {
      const b = mk("button", "in-star" + (i <= val ? " on" : ""), "★"); b.type = "button"; b.setAttribute("aria-label", String(i));
      b.addEventListener("click", () => { el.dataset.val = i; renderRating(el); el.dispatchEvent(new CustomEvent("in-change", {detail: i})); });
      el.appendChild(b);
    }
  }
  function renderSteps(el) {
    let items = []; try { items = JSON.parse(el.dataset.items || "[]"); } catch (e) {}
    const cur = Math.trunc(Number(el.dataset.current) || 0);
    el.replaceChildren(); el.setAttribute("role", "list");
    items.forEach((t, i) => { const li = mk("li", "", String(t)); li.dataset.state = i < cur ? "done" : i === cur ? "current" : "todo"; if (i === cur) li.setAttribute("aria-current", "step"); el.appendChild(li); });
  }
  function renderCrumbs(el) {
    let items = []; try { items = JSON.parse(el.dataset.items || "[]"); } catch (e) {}
    el.replaceChildren(); el.setAttribute("aria-label", "breadcrumb");
    items.forEach((t, i) => { if (i) el.appendChild(mk("span", "sep", "/")); const last = i === items.length - 1;
      const n = last ? mk("span", "", String(t)) : mk("a", "", String(t)); if (last) n.setAttribute("aria-current", "page"); else { n.href = "#"; n.addEventListener("click", e => { e.preventDefault(); el.dispatchEvent(new CustomEvent("in-change", {detail: i})); }); } el.appendChild(n); });
  }
  function renderPages(el) {
    const total = Math.max(1, Math.trunc(Number(el.dataset.pages) || 1)), cur = Math.min(total, Math.max(1, Math.trunc(Number(el.dataset.page) || 1)));
    el.replaceChildren(); el.setAttribute("aria-label", "pagination");
    const go = n => { n = Math.min(total, Math.max(1, n)); if (n === cur) return; el.dataset.page = n; renderPages(el); el.dispatchEvent(new CustomEvent("in-change", {detail: n})); };
    const btn = (txt, n, dis, current) => { const b = mk("button", "", txt); b.type = "button"; if (dis) b.disabled = true; if (current) b.setAttribute("aria-current", "page"); b.addEventListener("click", () => go(n)); el.appendChild(b); };
    btn("‹", cur - 1, cur === 1);
    const shown = new Set([1, total, cur - 1, cur, cur + 1]); let prev = 0;
    for (let n = 1; n <= total; n++) { if (!shown.has(n)) continue; if (n - prev > 1) { const e = mk("span", "", "…"); e.style.alignSelf = "center"; el.appendChild(e); } btn(String(n), n, false, n === cur); prev = n; }
    btn("›", cur + 1, cur === total);
  }
  const ANIM_INF = new Set(["pulse", "spin", "float", "blink", "kenburns"]);
  function applyAnim(el) {
    const d = el.dataset, name = d.anim, kids = d.stagger ? Array.from(el.children) : [el];
    kids.forEach((t, i) => {
      if (!name) { t.style.animation = ""; return; }
      const inf = ANIM_INF.has(name), dl = (Number(d.animDelay) || 0) + (d.stagger ? i * Number(d.stagger) : 0);
      t.style.animation = "in-" + name + " " + (d.animDur || (name === "kenburns" ? 14000 : inf ? 1200 : 400)) + "ms ease " + dl + "ms " + (d.animRep || (inf ? "infinite" : "1")) + (name === "kenburns" ? " alternate" : "") + " both";
    });
  }
  const TRD = {instant: 0, fast: 120, normal: 250, slow: 400, slower: 600};
  const trans = el => { if (!el.dataset.tr) setS(el, "transition", "background-color .15s ease,color .15s ease,box-shadow .15s ease,opacity .15s ease,scale .15s ease,translate .15s ease"); };
  const elevCss = v => { let l = typeof v === "number" ? v : (ELEVN[v] !== undefined ? ELEVN[v] : parseInt(v) || 0); l = Math.max(0, Math.min(5, l)); const e = ELEV[l]; return l ? "0 " + e[1] + "px " + e[0] + "px " + e[2] + "px rgba(0,0,0," + (e[3] * 2) + ")" : "none"; };
  const cls = (el, c) => el.classList.add(c);
  const edge = n => (el, v) => setS(el, n, px(v) + " solid var(--in-border)");
  const ovf = n => (el, v) => setS(el, n, v === "scroll" ? "auto" : v);
  // ---- نظام الثيم (تبديل فوري + حفظ) ----
  const theme = { set(m) { const r = document.documentElement; if (m === "dark" || m === "light") r.setAttribute("data-theme", m); else r.removeAttribute("data-theme");
      try { if (m === "dark" || m === "light") localStorage.setItem("in-theme", m); else localStorage.removeItem("in-theme"); } catch (e) {} epoch++; run(); },
    isDark() { const a = document.documentElement.getAttribute("data-theme"); return a === "dark" || (a !== "light" && window.matchMedia("(prefers-color-scheme: dark)").matches); },
    toggle() { theme.set(theme.isDark() ? "light" : "dark"); } };
  const BP = {sm: 360, md: 600, lg: 840, xl: 1200}, SFX = /^(.+)_(sm|md|lg|xl|dark|print)$/, RANK = {sm: 1, md: 2, lg: 3, xl: 4, dark: 5, print: 6};
  const sfxMatch = s => s === "dark" ? theme.isDark() : s === "print" ? window.matchMedia("print").matches : window.innerWidth >= BP[s];

  const P = {
    text: (el, v) => { if (!isField(kind(el))) el.textContent = v == null ? "" : String(v); },
    label: (el, v) => { const k = kind(el); if (isField(k)) el.setAttribute("aria-label", v); else el.textContent = v == null ? "" : String(v); },
    title: (el, v) => { if (el.tagName === "DETAILS") { let sm = el.querySelector(":scope>summary"); if (!sm) { sm = document.createElement("summary"); sm.className = "in-summary"; el.prepend(sm); } sm.textContent = v == null ? "" : String(v); } else el.title = v; }, tooltip: (el, v) => { el.title = v; },
    description: (el, v) => el.setAttribute("aria-description", v), ariaLabel: (el, v) => el.setAttribute("aria-label", v), aria_label: (el, v) => el.setAttribute("aria-label", v),
    value: (el, v) => { const k = kind(el);
      if (k === "progress") { el.max = 100; el.value = num(v) || 0; }
      else if (k === "rating") { el.dataset.val = num(v) || 0; renderRating(el); }
      else if (k === "meter") { el.value = num(v) || 0; }
      else if (k === "text") el.textContent = v;
      else if (el.type === "checkbox") el.checked = truthy(v);
      else if (String(el.value) !== String(v == null ? "" : v)) el.value = v == null ? "" : v; },
    checked: (el, v) => { el.checked = truthy(v); },
    placeholder: (el, v) => { el.placeholder = v; },
    type: (el, v) => { if (el.tagName === "INPUT" && kind(el) === "input") el.type = v; },
    src: (el, v) => { el.setAttribute("src", v); }, url: (el, v) => { el.setAttribute(el.tagName === "A" ? "href" : "src", v); },
    href: (el, v) => { el.setAttribute("href", v); }, alt: (el, v) => { el.alt = v; }, fit: (el, v) => setS(el, "object-fit", v),
    visible: (el, v) => { el.hidden = !truthy(v); },
    open: (el, v) => { if (el.tagName === "DETAILS") el.open = truthy(v); else el.hidden = !truthy(v); },
    enabled: (el, v) => { const d = !truthy(v); if ("disabled" in el) el.disabled = d; el.setAttribute("aria-disabled", d); },
    readonly: (el, v) => { el.readOnly = truthy(v); }, autofocus: (el, v) => { if (truthy(v)) el.autofocus = true; },
    multiline: () => {}, rows: (el, v) => { if (el.tagName === "TEXTAREA") el.rows = v; },
    name: (el, v) => { el.setAttribute("name", v); }, id: () => {}, class: (el, v) => { String(v).split(/\s+/).filter(Boolean).forEach(c => el.classList.add(c)); },
    role: (el, v) => el.setAttribute("role", v), lang: (el, v) => el.setAttribute("lang", v), dir: (el, v) => el.setAttribute("dir", v),
    min: (el, v) => { el.min = v; }, max: (el, v) => { if (kind(el) === "rating") { el.dataset.max = num(v) || 5; renderRating(el); } else el.max = v; }, step: (el, v) => { el.step = v; },
    icon: (el, v) => { el.dataset.icon = v; if (!el.textContent) el.setAttribute("aria-hidden", "true"); },
    ratio: (el, v) => setS(el, "aspect-ratio", String(v).replace(":", "/")),
    aspect: (el, v) => setS(el, "aspect-ratio", String(v).replace(":", "/")),
    width: (el, v) => setS(el, "width", len(v)), height: (el, v) => setS(el, "height", len(v)),
    min_width: (el, v) => setS(el, "min-width", len(v)), max_width: (el, v) => setS(el, "max-width", len(v)),
    min_height: (el, v) => setS(el, "min-height", len(v)), max_height: (el, v) => setS(el, "max-height", len(v)),
    weight: (el, v) => { if (kind(el) === "text") setS(el, "font-weight", v); else setS(el, "flex", num(v) + " 1 0"); },
    flex: (el, v) => setS(el, "flex", v),
    padding: spacing("padding", "all"), padding_left: spacing("padding", "left"), padding_right: spacing("padding", "right"), padding_top: spacing("padding", "top"), padding_bottom: spacing("padding", "bottom"), padding_x: spacing("padding", "x"), padding_y: spacing("padding", "y"),
    margin: spacing("margin", "all"), margin_left: spacing("margin", "left"), margin_right: spacing("margin", "right"), margin_top: spacing("margin", "top"), margin_bottom: spacing("margin", "bottom"), margin_x: spacing("margin", "x"), margin_y: spacing("margin", "y"),
    gap: (el, v) => setS(el, "gap", sp(v)), row_gap: (el, v) => setS(el, "row-gap", sp(v)), column_gap: (el, v) => setS(el, "column-gap", sp(v)),
    align: (el, v) => { const k = kind(el);
      if (k === "text" || k === "button" || k === "link") { setS(el, "text-align", v === "center" ? "center" : (v === "right" || v === "end") ? "end" : "start"); return; }
      if (k === "row" || k === "header" || k === "topbar" || k === "bottombar") { setS(el, "justify-content", JU[v] || v); return; }
      if (k === "box" || k === "card") { setS(el, "align-items", AL[v] || v); return; }
      setS(el, "align-items", AL[v] || v); },
    valign: (el, v) => { const k = kind(el); setS(el, k === "col" || k === "box" || k === "card" ? "justify-content" : "align-items", (JU[v] || AL[v] || v)); },
    justify: (el, v) => setS(el, kind(el) === "row" ? "justify-content" : "justify-content", JU[v] || v),
    direction: (el, v) => { setS(el, "flex-direction", v === "row" || v === "horizontal" ? "row" : "column"); },
    columns: (el, v) => { setS(el, "display", "grid"); setS(el, "grid-template-columns", "repeat(" + num(v) + ", minmax(0, 1fr))"); },
    wrap: (el, v) => { if (kind(el) === "text") setS(el, "white-space", truthy(v) ? "normal" : "nowrap"); else setS(el, "flex-wrap", truthy(v) ? "wrap" : "nowrap"); },
    background: setBg, bg: setBg,
    fill: setBg,
    canvas: (el, v) => { const b = bgCss(v); el.style.background = b; document.body.style.background = b; },
    color: (el, v) => { const k = kind(el);
      if ((k === "button" || k === "badge" || k === "tag") && !el.dataset.hasBg) setS(el, "background", col(v)); else setS(el, "color", col(v)); },
    textColor: (el, v) => setS(el, "color", col(v)),
    radius: (el, v) => setS(el, "border-radius", RAD[v] !== undefined ? RAD[v] + "px" : px(v)),
    border: (el, v) => { setS(el, "border", px(v) + " " + (el.dataset.bs || "solid") + " var(--in-border)"); }, border_color: (el, v) => setS(el, "border-color", col(v)), borderColor: (el, v) => setS(el, "border-color", col(v)),
    opacity: (el, v) => setS(el, "opacity", v),
    // Fx: حدّ متقطّع · شفافية الخلفية فقط · نقوش · زخرفة النص · ‏maxLines اسم المحرّك الأصلي
    border_style: (el, v) => { el.dataset.bs = v; setS(el, "border-style", v); },
    bg_opacity: (el, v) => bgSet(el, "o", pct(v)),
    pattern: (el, v) => bgSet(el, "pat", String(v)), pattern_color: (el, v) => bgSet(el, "pc", col(v)), pattern_size: (el, v) => bgSet(el, "ps", num(v) || 12),
    decoration: (el, v) => setS(el, "text-decoration", v),
    // Fx: أوزان دقيقة · ظلّ النص · إزاحة (translate) — بدلاً من transform كي لا تتعارض مع rotate/scale
    font_weight: (el, v) => setS(el, "font-weight", v),
    // text_shadow="dx dy blur لون[, …]" — نفس صيغة المحرّك الأصلي (rin_indsin_typography.h)
    text_shadow: (el, v) => { const s = String(v).trim(); if (!s || s === "none") { setS(el, "text-shadow", "none"); return; }
      setS(el, "text-shadow", s.split(",").map(p => { const n = []; let c = ""; p.trim().split(/\s+/).forEach(x => { if (n.length < 3 && /^-?(\d+\.?\d*|\.\d+)(px)?$/.test(x)) n.push(parseFloat(x)); else c = x; });
        return [n[0] || 0, n[1] || 0, n[2] || 0].map(x => x + "px").join(" ") + " " + (c ? col(c) : "rgba(0,0,0,.63)"); }).join(",")); },
    translate_x: (el, v) => { setS(el, "--fx-tx", px(v)); setS(el, "translate", "var(--fx-tx,0px) var(--fx-ty,0px)"); },
    translate_y: (el, v) => { setS(el, "--fx-ty", px(v)); setS(el, "translate", "var(--fx-tx,0px) var(--fx-ty,0px)"); },
    maxLines: (el, v) => { setS(el, "display", "-webkit-box"); setS(el, "-webkit-line-clamp", v); setS(el, "-webkit-box-orient", "vertical"); setS(el, "overflow", "hidden"); },
    elevation: (el, v) => { let l = typeof v === "number" ? v : (ELEVN[v] !== undefined ? ELEVN[v] : parseInt(v) || 0); l = Math.max(0, Math.min(5, l));
      const e = ELEV[l]; setS(el, "box-shadow", l ? "0 " + e[1] + "px " + e[0] + "px " + e[2] + "px rgba(0,0,0," + (e[3] * 2) + ")" : "none"); },
    shadow: (el, v) => { const n = num(v); if (n > 0) setS(el, "box-shadow", "0 " + n / 2.5 + "px " + n + "px rgba(0,0,0,.47)"); },
    shadowColor: (el, v) => setS(el, "--in-shadow-color", col(v)), shadowY: () => {},
    z: (el, v) => { setS(el, "z-index", v); if (!el.style.position) setS(el, "position", "relative"); },
    size: (el, v) => { const t = FS[v]; if (t) { setS(el, "font-size", t[0] + "px"); setS(el, "font-weight", t[1]); } else setS(el, "font-size", px(v)); },
    bold: (el, v) => setS(el, "font-weight", truthy(v) ? 700 : 400), italic: (el, v) => setS(el, "font-style", truthy(v) ? "italic" : "normal"),
    underline: (el, v) => setS(el, "text-decoration", truthy(v) ? "underline" : "none"),
    font: (el, v) => setS(el, "font-family", v), family: (el, v) => setS(el, "font-family", v),
    line_height: (el, v) => setS(el, "line-height", v), letter_spacing: (el, v) => setS(el, "letter-spacing", px(v)),
    transform: (el, v) => setS(el, "text-transform", v === "upper" ? "uppercase" : v === "lower" ? "lowercase" : v === "title" ? "capitalize" : v),
    text_transform: (el, v) => setS(el, "text-transform", v), labelSize: (el, v) => setS(el, "font-size", px(v)),
    max_lines: (el, v) => { setS(el, "display", "-webkit-box"); setS(el, "-webkit-line-clamp", v); setS(el, "-webkit-box-orient", "vertical"); setS(el, "overflow", "hidden"); },
    variant: (el, v) => { el.dataset.variant = v; const k = kind(el);
      if (k === "button") { if (v === "outline" || v === "outlined") { setS(el, "background", "transparent"); setS(el, "color", "var(--in-primary)"); setS(el, "border", "1px solid var(--in-primary)"); }
        else if (v === "ghost" || v === "text" || v === "link") { setS(el, "background", "transparent"); setS(el, "color", "var(--in-primary)"); }
        else if (v === "gradient") setS(el, "background", "linear-gradient(135deg,var(--in-primary),var(--in-info))"); } },
    tone: (el, v) => { const k = kind(el); const c = "var(--in-" + (ROLES.has(v) ? v : "primary") + ")";
      if (k === "progress") setS(el, "accent-color", c); else if (k === "banner") { setS(el, "border-inline-start", "4px solid " + c); setS(el, "background", "color-mix(in srgb," + c + " 12%, transparent)"); setS(el, "padding", "10px 14px"); setS(el, "border-radius", "8px"); } else if (k === "button" || k === "badge" || k === "tag") { if (!el.dataset.hasBg) setS(el, "background", c); } else setS(el, "color", c); },
    gradient: (el, v) => setS(el, "background", bgCss(Array.isArray(v) ? v.join(",") : v)),
    message: (el, v) => { el.textContent = v == null ? "" : String(v); }, initials: (el, v) => { el.textContent = v == null ? "" : String(v); el.setAttribute("aria-label", v); },
    maxlength: (el, v) => { el.maxLength = num(v); }, secure: (el, v) => { if (el.tagName === "INPUT") el.type = truthy(v) ? "password" : "text"; },
    loading: (el, v) => { const l = truthy(v); el.setAttribute("aria-busy", l); if ("disabled" in el) el.disabled = l; el.style.opacity = l ? .6 : ""; },
    error: (el, v) => { const e = v != null && v !== "" && v !== false; el.setAttribute("aria-invalid", e); el.style.borderColor = e ? "var(--in-danger)" : ""; if (typeof v === "string") el.title = v; },
    cursor: (el, v) => setS(el, "cursor", v), overflow: (el, v) => setS(el, "overflow", v === "scroll" ? "auto" : v),
    position: (el, v) => setS(el, "position", v), left: (el, v) => setS(el, "left", px(v)), top: (el, v) => setS(el, "top", px(v)),
    right: (el, v) => setS(el, "right", px(v)), bottom: (el, v) => setS(el, "bottom", px(v)),
    rotate: (el, v) => setS(el, "rotate", num(v) + "deg"), scale: (el, v) => setS(el, "scale", v), display: (el, v) => setS(el, "display", v),
    // ---- Pro: تخطيط ----
    col_span: (el, v) => setS(el, "grid-column", "span " + num(v)), row_span: (el, v) => setS(el, "grid-row", "span " + num(v)),
    columns_min: (el, v) => { setS(el, "display", "grid"); setS(el, "grid-template-columns", "repeat(auto-fill, minmax(min(" + px(v) + ", 100%), 1fr))"); },
    align_self: (el, v) => setS(el, "align-self", AL[v] || v), order: (el, v) => setS(el, "order", v),
    sticky: (el, v) => { if (v === false || v === "false") { setS(el, "position", "static"); return; } setS(el, "position", "sticky"); setS(el, "top", v === true || v === "true" ? "0px" : px(v)); setS(el, "z-index", 100); },
    inset: (el, v) => setS(el, "inset", px(v)), center: (el, v) => { if (truthy(v)) { setS(el, "margin-inline", "auto"); } },
    overflow_x: ovf("overflow-x"), overflow_y: ovf("overflow-y"),
    snap: (el, v) => { setS(el, "scroll-snap-type", (v === true || v === "true" ? "x" : v) + " mandatory"); setS(el, "overflow-" + (v === "y" ? "y" : "x"), "auto"); cls(el, "in-snap"); },
    border_top: edge("border-top"), border_bottom: edge("border-bottom"), border_left: edge("border-left"), border_right: edge("border-right"),
    // ---- Pro: مظهر ----
    blur: (el, v) => setS(el, "filter", "blur(" + px(v) + ")"), filter: (el, v) => setS(el, "filter", v),
    backdrop_blur: (el, v) => { setS(el, "backdrop-filter", "blur(" + px(v) + ")"); setS(el, "-webkit-backdrop-filter", "blur(" + px(v) + ")"); },
    glass: (el, v) => { if (!truthy(v)) return; setS(el, "backdrop-filter", "blur(16px) saturate(1.4)"); setS(el, "-webkit-backdrop-filter", "blur(16px) saturate(1.4)");
      setS(el, "background", "color-mix(in srgb, var(--in-surface) 60%, transparent)"); setS(el, "border", "1px solid color-mix(in srgb, var(--in-border) 60%, transparent)"); },
    outline: (el, v) => setS(el, "outline", px(v) + " solid var(--in-primary)"), outline_color: (el, v) => setS(el, "outline-color", col(v)),
    ring: (el, v) => setS(el, "box-shadow", "0 0 0 " + px(v) + " color-mix(in srgb, var(--in-primary) 35%, transparent)"),
    text_gradient: (el, v) => { setS(el, "background", bgCss(v)); setS(el, "-webkit-background-clip", "text"); setS(el, "background-clip", "text"); setS(el, "-webkit-text-fill-color", "transparent"); setS(el, "color", "transparent"); },
    clip: (el, v) => { setS(el, "overflow", "hidden"); setS(el, "border-radius", v === "circle" ? "50%" : v === "pill" ? "9999px" : px(v)); },
    truncate: (el, v) => { if (truthy(v)) { setS(el, "overflow", "hidden"); setS(el, "text-overflow", "ellipsis"); setS(el, "white-space", "nowrap"); } },
    nowrap: (el, v) => setS(el, "white-space", truthy(v) ? "nowrap" : "normal"), text_align: (el, v) => setS(el, "text-align", v === "right" ? "end" : v === "left" ? "start" : v),
    select: (el, v) => setS(el, "user-select", truthy(v) ? "text" : "none"), pointer_events: (el, v) => setS(el, "pointer-events", truthy(v) ? "auto" : "none"),
    // ---- Pro: حالات التفاعل (CSS vars + أصناف؛ بلا JS عند المرور) ----
    hover_bg: (el, v) => { setS(el, "--h-bg", bgCss(v)); cls(el, "in-hbg"); trans(el); }, hover_color: (el, v) => { setS(el, "--h-color", col(v)); cls(el, "in-hco"); trans(el); },
    hover_scale: (el, v) => { setS(el, "--h-scale", v); cls(el, "in-hsc"); trans(el); }, hover_opacity: (el, v) => { setS(el, "--h-opacity", v); cls(el, "in-hop"); trans(el); },
    hover_elevation: (el, v) => { setS(el, "--h-shadow", elevCss(v)); cls(el, "in-hsh"); trans(el); }, hover_lift: (el, v) => { setS(el, "--h-lift", "-" + Math.abs(num(v)) + "px"); cls(el, "in-hlf"); trans(el); },
    active_scale: (el, v) => { setS(el, "--a-scale", v); cls(el, "in-asc"); trans(el); },
    focus_ring: (el, v) => { if (v !== true && v !== "true") setS(el, "--fr", col(v)); cls(el, "in-fr"); },
    transition: (el, v) => { el.dataset.tr = "1"; const ms = TRD[v] !== undefined ? TRD[v] : num(v); setS(el, "transition", "all " + (ms || 0) + "ms ease"); },
    // ---- Pro: حركة ----
    animate: (el, v) => { el.dataset.anim = v === false || v === "false" || v === "none" ? "" : String(v); applyAnim(el); },
    duration: (el, v) => { el.dataset.animDur = TRD[v] !== undefined ? TRD[v] : num(v); applyAnim(el); },
    delay: (el, v) => { el.dataset.animDelay = num(v) || 0; applyAnim(el); }, repeat: (el, v) => { el.dataset.animRep = v === true || v === "true" ? "infinite" : String(v); applyAnim(el); },
    stagger: (el, v) => { el.dataset.stagger = num(v) || 0; applyAnim(el); },
    // ---- Pro: مكوّنات ----
    selected: (el, v) => { const t = truthy(v); el.setAttribute("aria-selected", t); el.classList.toggle("is-selected", t); },
    active: (el, v) => { const t = truthy(v); if (t) el.setAttribute("aria-current", "true"); else el.removeAttribute("aria-current"); el.classList.toggle("is-active", t); },
    level: (el, v) => el.setAttribute("aria-level", v),
    items: (el, v) => { if (typeof v === "string") v = v.split(",").map(x => x.trim()).filter(Boolean); el.dataset.items = JSON.stringify(v || []); const k = kind(el); if (k === "steps") renderSteps(el); else if (k === "breadcrumb") renderCrumbs(el); },
    current: (el, v) => { if (kind(el) === "pagination") { el.dataset.page = num(v) || 1; renderPages(el); return; } el.dataset.current = num(v) || 0; if (kind(el) === "steps") renderSteps(el); },
    total: (el, v) => { el.dataset.pages = num(v) || 1; renderPages(el); },
    pages: (el, v) => { el.dataset.pages = num(v) || 1; renderPages(el); }, page: (el, v) => { el.dataset.page = num(v) || 1; renderPages(el); },
    // ---- Pro 2 ----
    tip: (el, v) => { el.dataset.tip = v == null ? "" : v; cls(el, "in-tip"); if (!el.hasAttribute("tabindex") && !/^(BUTTON|A|INPUT|SELECT|TEXTAREA|SUMMARY)$/.test(el.tagName)) el.tabIndex = 0; },
    tip_pos: (el, v) => { el.dataset.tipPos = v; },
    hover_border: (el, v) => { setS(el, "--h-bd", col(v)); cls(el, "in-hbd"); trans(el); },
    focus_bg: (el, v) => { setS(el, "--f-bg", bgCss(v)); cls(el, "in-fbg"); trans(el); }, focus_border: (el, v) => { setS(el, "--f-bd", col(v)); cls(el, "in-fbd"); trans(el); },
    // ---- وسائط (Fx Media): نقطة تركيز · تحميل كسول · تدرّج حماية · تكبير · مقارنة قبل/بعد ----
    link_title: (el, v) => { el.dataset.lcTitle = v; if (kind(el) === "linkcard") renderLinkCard(el); }, link_desc: (el, v) => { el.dataset.lcDesc = v; if (kind(el) === "linkcard") renderLinkCard(el); },
    link_image: (el, v) => { el.dataset.lcImage = v; if (kind(el) === "linkcard") renderLinkCard(el); }, embed: (el, v) => { el.dataset.lcEmbed = truthy(v) ? "1" : ""; if (kind(el) === "linkcard") renderLinkCard(el); },
    images: (el, v) => { el.dataset.galImages = Array.isArray(v) ? v.join("|") : String(v); if (kind(el) === "gallery") renderGallery(el); else if (kind(el) === "slideshow") renderSlides(el); }, captions: (el, v) => { el.dataset.galCaptions = Array.isArray(v) ? v.join("|") : String(v); if (kind(el) === "gallery") renderGallery(el); else if (kind(el) === "slideshow") renderSlides(el); },
    gallery_min: (el, v) => setS(el, "--gmin", num(v) + "px"), gallery_ratio: (el, v) => setS(el, "--gar", String(v).replace(":", "/")),
    track: (el, v) => { el.dataset.auTitle = v; if (kind(el) === "audioplayer") renderAudio(el); }, artist: (el, v) => { el.dataset.auArtist = v; if (kind(el) === "audioplayer") renderAudio(el); },
    cover: (el, v) => { el.dataset.auCover = v; if (kind(el) === "audioplayer") renderAudio(el); },
    shimmer: (el, v) => { if (!truthy(v)) { el.classList.remove("in-shim"); return; } const vid = el.tagName === "VIDEO"; if (!vid && el.tagName !== "IMG") return;
      if (!vid && el.getAttribute("src") && el.complete && el.naturalWidth) return; el.classList.add("in-shim");
      const ev = vid ? "loadeddata" : "load", done = e => { if (e && e.type === "error" && !el.getAttribute("src")) return; el.classList.remove("in-shim"); el.classList.add("is-in"); el.removeEventListener(ev, done); el.removeEventListener("error", done); }; el.addEventListener(ev, done); el.addEventListener("error", done); },
    duotone: (el, v) => { const [a, b] = String(v).split("|"); const key = a + "|" + b; DUO.m = DUO.m || {};
      if (!DUO.m[key]) { const rgb = c => { const t = document.createElement("span"); t.style.color = col(c); document.body.appendChild(t); const m = getComputedStyle(t).color.match(/[\d.]+/g) || [0, 0, 0]; t.remove(); return m.slice(0, 3).map(n => +(+n / 255).toFixed(4)); };
        const A = rgb(a), B = rgb(b), id = "in-duo-" + (++DUO.n); let host = document.getElementById("in-duo-defs");
        if (!host) { host = document.createElementNS("http://www.w3.org/2000/svg", "svg"); host.id = "in-duo-defs"; host.setAttribute("aria-hidden", "true"); host.style.cssText = "position:absolute;width:0;height:0;overflow:hidden"; document.body.appendChild(host); }
        host.insertAdjacentHTML("beforeend", '<filter id="' + id + '" color-interpolation-filters="sRGB"><feColorMatrix type="matrix" values="0.2126 0.7152 0.0722 0 0 0.2126 0.7152 0.0722 0 0 0.2126 0.7152 0.0722 0 0 0 0 0 1 0"/><feComponentTransfer><feFuncR type="table" tableValues="' + A[0] + ' ' + B[0] + '"/><feFuncG type="table" tableValues="' + A[1] + ' ' + B[1] + '"/><feFuncB type="table" tableValues="' + A[2] + ' ' + B[2] + '"/></feComponentTransfer></filter>');
        DUO.m[key] = id; }
      el.style.filter = "url(#" + DUO.m[key] + ")"; },
    parallax: (el, v) => { if (!truthy(v) || matchMedia("(prefers-reduced-motion: reduce)").matches) return; PX.add(el); el.style.scale = "1.18"; pxInstall(); pxTick(); },
    inview: (el, v) => { if (!truthy(v) || el.tagName !== "VIDEO" || !window.IntersectionObserver) return; el.muted = true; el.loop = true; el.playsInline = true;
      const io = new IntersectionObserver(es => es.forEach(e => { if (e.isIntersecting) el.play().catch(() => {}); else el.pause(); }), { threshold: 0.5 }); io.observe(el); },
    slide_interval: (el, v) => { el.dataset.ssInterval = num(v); if (kind(el) === "slideshow") renderSlides(el); },
    slide_zoom: (el, v) => { el.classList.toggle("in-ss-zoom", truthy(v)); },
    object_position: (el, v) => setS(el, "object-position", v),
    lazy: (el, v) => { if (truthy(v)) { el.setAttribute("loading", "lazy"); el.setAttribute("decoding", "async"); } else { el.removeAttribute("loading"); } },
    media_scrim: (el, v) => { const s = String(v), i = s.indexOf("|"), dir = i < 0 ? s : s.slice(0, i), c = col(i < 0 ? "alpha(#000000,65%)" : s.slice(i + 1)), g = {bottom: "to top", top: "to bottom", left: "to right", right: "to left"}[dir];
      setS(el, "--in-mscrim", dir === "full" || !g ? c : "linear-gradient(" + g + "," + c + ",transparent 70%)"); cls(el, "in-mscrim"); },
    lightbox: (el, v) => { if (v === false || v === "false" || v === "" || v == null) { delete el.dataset.lightbox; el.style.cursor = ""; return; }
      el.dataset.lightbox = (v === true || v === "true") ? "default" : String(v); el.style.cursor = "zoom-in"; el.setAttribute("aria-haspopup", "dialog");
      if (!/^(A|BUTTON|INPUT)$/.test(el.tagName) && !el.hasAttribute("tabindex")) el.tabIndex = 0; lbInstall(); },
    before: (el, v) => { el.dataset.cmpBefore = v; if (kind(el) === "compare") renderCompare(el); }, after: (el, v) => { el.dataset.cmpAfter = v; if (kind(el) === "compare") renderCompare(el); },
    split: (el, v) => { el.dataset.cmpSplit = num(v); if (el._cmpSet) el._cmpSet(num(v)); },
    before_label: (el, v) => { el.dataset.cmpBeforeLabel = v; if (kind(el) === "compare") renderCompare(el); }, after_label: (el, v) => { el.dataset.cmpAfterLabel = v; if (kind(el) === "compare") renderCompare(el); },
    compare_alt: (el, v) => { el.dataset.cmpAlt = v; if (kind(el) === "compare") renderCompare(el); },
    scrim: (el, v) => el.classList.toggle("in-scrim", truthy(v)), dismissible: (el, v) => { if (truthy(v)) el.setAttribute("data-dismiss", ""); else el.removeAttribute("data-dismiss"); },
    reveal: (el, v) => { if (v === false || v === "false" || v === "none") { el.dataset.reveal = ""; el.style.opacity = ""; return; } if (el.dataset.reveal) return; el.dataset.reveal = v === true || v === "true" ? "slideUp" : String(v); if (!REDUCED() && io) el.style.opacity = "0"; observe(el); },
    scroll_progress: (el, v) => { if (!truthy(v)) return; if (!spEls.includes(el)) spEls.push(el); if (!spOn) { spOn = true; window.addEventListener("scroll", spUpdate, {passive: true}); window.addEventListener("resize", spUpdate); } spUpdate(); },
    count_to: (el, v) => countTo(el, num(v) || 0), count_prefix: (el, v) => { el.dataset.cpre = v == null ? "" : v; }, count_suffix: (el, v) => { el.dataset.csuf = v == null ? "" : v; }, count_decimals: (el, v) => { el.dataset.cdec = num(v) || 0; },
    hotkey: (el, v) => { const parts = String(v).toLowerCase().split("+").map(x => x.trim()); const k = parts[parts.length - 1]; const mod = parts.includes("ctrl") || parts.includes("mod") || parts.includes("cmd");
      hotkeys.push({el, k, mod, shift: parts.includes("shift"), alt: parts.includes("alt")}); if (!el.title) el.title = String(v); },
    route: (el, v) => { el.dataset.route = v; if (!route.els.includes(el)) route.els.push(el); route.apply(); },
    go: (el, v) => { el.dataset.go = v; if (!route.links.includes(el)) { route.links.push(el); el.addEventListener("click", e => { e.preventDefault(); route.go(el.dataset.go); }); if (el.tagName === "A") el.setAttribute("href", "#" + v); if (!/^(BUTTON|A|INPUT)$/.test(el.tagName)) { el.setAttribute("role", "link"); el.tabIndex = 0; el.style.cursor = "pointer"; el.addEventListener("keydown", e => { if (e.key === "Enter") { e.preventDefault(); route.go(el.dataset.go); } }); } } route.apply(); },
    delta: (el, v) => { if (kind(el) === "stat") { el.dataset.sd = v == null ? "" : v; renderStat(el); } },
    data: (el, v) => { if (typeof v === "string") { const lb = [], vs = []; v.split(",").map(x => x.trim()).filter(Boolean).forEach(e => { const c = e.indexOf(":"); if (c < 0) { lb.push(""); vs.push(Number(e)); } else { lb.push(e.slice(0, c)); vs.push(Number(e.slice(c + 1))); } }); v = vs; if (lb.some(Boolean) && !el.dataset.labels) el.dataset.labels = JSON.stringify(lb); } el.dataset.data = JSON.stringify(Array.isArray(v) ? v : []); renderChart(el); },
    diameter: (el, v) => { setS(el, "width", px(v)); setS(el, "height", px(v)); },
    values: (el, v) => { el.dataset.showValues = truthy(v) ? "true" : ""; if (kind(el) === "barchart") renderChart(el); }, labels: (el, v) => { el.dataset.labels = JSON.stringify(typeof v === "string" ? v.split(",").map(x => x.trim()) : (v || [])); if (/^(sparkline|barchart|donut)$/.test(kind(el))) renderChart(el); },
    page_size: (el, v) => { el.dataset.ps = num(v) || 0; if (kind(el) === "datatable") renderTable(el); },
    speed: (el, v) => { initMarquee(el); el.style.setProperty("--mq", (num(v) || 20) + "s"); }
  };


  // ---- Pro 2: كشف عند التمرير، سحب، مسارات، رسوم، جداول ----
  const REDUCED = () => { try { return window.matchMedia("(prefers-reduced-motion: reduce)").matches; } catch (e) { return false; } };
  const io = "IntersectionObserver" in window ? new IntersectionObserver(es => es.forEach(en => { if (!en.isIntersecting) return; const el = en.target; io.unobserve(el);
    if (el.dataset.reveal) { el.style.opacity = ""; el.style.animation = "in-" + el.dataset.reveal + " " + (el.dataset.animDur || 500) + "ms ease " + (Number(el.dataset.animDelay) || 0) + "ms 1 both"; }
    el.dispatchEvent(new CustomEvent("in-visible")); }), {threshold: 0.15}) : null;
  const observe = el => { if (io && !REDUCED()) io.observe(el); else { if (el.dataset.reveal) el.style.opacity = ""; setTimeout(() => el.dispatchEvent(new CustomEvent("in-visible")), 0); } };
  function watchSwipe(el) {
    if (el._sw) return; el._sw = 1; let x0 = 0, y0 = 0, t0 = 0;
    el.addEventListener("pointerdown", e => { x0 = e.clientX; y0 = e.clientY; t0 = Date.now(); });
    el.addEventListener("pointerup", e => { const dx = e.clientX - x0, dy = e.clientY - y0; if (Date.now() - t0 < 700 && Math.abs(dx) > 50 && Math.abs(dy) < 40) el.dispatchEvent(new CustomEvent(dx < 0 ? "in-swipel" : "in-swiper")); });
  }
  const route = { els: [], links: [],
    cur() { const h = location.hash.replace(/^#/, ""); return h === "" ? "/" : (h[0] === "/" ? h : "/" + h); },
    match(pat, cur) { if (pat === "*") return true; const a = String(pat).split("/").filter(Boolean), b = cur.split("/").filter(Boolean);
      for (let i = 0; i < a.length; i++) { if (a[i] === "*") return true; if (i >= b.length) return false; if (a[i][0] !== ":" && a[i] !== b[i]) return false; } return a.length === b.length; },
    apply() { const c = route.cur(); route.els.forEach(e => { e.hidden = !route.match(e.dataset.route, c); });
      route.links.forEach(e => { const on = e.dataset.go === c || (e.dataset.go !== "/" && c.startsWith(e.dataset.go + "/")); if (on) e.setAttribute("aria-current", "page"); else e.removeAttribute("aria-current"); e.classList.toggle("is-active", on); }); },
    go(p) { p = String(p); location.hash = "#" + (p[0] === "/" ? p : "/" + p); } };
  window.addEventListener("hashchange", () => route.apply());
  let deferredInstall = null; window.addEventListener("beforeinstallprompt", e => { e.preventDefault(); deferredInstall = e; });
  const hotkeys = []; document.addEventListener("keydown", e => { for (const h of hotkeys) { if (e.key.toLowerCase() === h.k && !!(e.ctrlKey || e.metaKey) === h.mod && e.shiftKey === h.shift && e.altKey === h.alt) { if (!document.body.contains(h.el)) continue; e.preventDefault(); if (h.el.matches("input,textarea,select")) h.el.focus(); else h.el.click(); return; } } });
  document.addEventListener("click", e => document.querySelectorAll("details.in-dropdown[open]").forEach(d => { if (!d.contains(e.target)) d.open = false; }));
  document.addEventListener("keydown", e => { if (e.key === "Escape") { document.querySelectorAll("details.in-dropdown[open]").forEach(d => { d.open = false; }); document.querySelectorAll(".in-dialog[data-dismiss]:not([hidden])").forEach(d => d.dispatchEvent(new CustomEvent("in-close"))); } });
  document.addEventListener("pointerdown", e => document.querySelectorAll(".in-dialog[data-dismiss]:not([hidden])").forEach(d => { if (!d.contains(e.target)) d.dispatchEvent(new CustomEvent("in-close")); }));
  const spEls = []; let spOn = false;
  const spUpdate = () => { const h = document.documentElement, max = h.scrollHeight - h.clientHeight, pct = max > 0 ? Math.min(100, Math.max(0, (window.scrollY / max) * 100)) : 0; spEls.forEach(e => { if (e.tagName === "PROGRESS") { e.max = 100; e.value = pct; } else setS(e, "width", pct + "%"); }); };
  const PAL = ["var(--in-primary)", "#2F7DC4", "#2EB872", "#E5A100", "#D14545", "#8E44AD", "#16A085", "#7F8C8D"];
  const svgNS = "http://www.w3.org/2000/svg", sv = (t, a) => { const n = document.createElementNS(svgNS, t); for (const k in a) n.setAttribute(k, a[k]); return n; };
  const nums = el => { try { return JSON.parse(el.dataset.data || "[]").map(Number).filter(x => isFinite(x)); } catch (e) { return []; } };
  const labs = el => { try { return JSON.parse(el.dataset.labels || "[]").map(String); } catch (e) { return []; } };
  function renderChart(el) {
    const k = kind(el), d = nums(el), lb = labs(el); el.replaceChildren(); el.setAttribute("role", "img"); el.setAttribute("aria-label", (el.dataset.alabel || k) + ": " + d.join(", "));
    if (!d.length) return;
    if (k === "sparkline") { const mx = Math.max(...d), mn = Math.min(...d), r = mx - mn || 1, n = d.length;
      const pts = d.map((y, i) => [n === 1 ? 50 : (i / (n - 1)) * 100, 28 - ((y - mn) / r) * 26]);
      const svg = sv("svg", {viewBox: "0 0 100 30", preserveAspectRatio: "none"});
      svg.appendChild(sv("polygon", {points: "0,30 " + pts.map(p => p.join(",")).join(" ") + " 100,30", fill: "var(--in-primary)", opacity: ".15"}));
      svg.appendChild(sv("polyline", {points: pts.map(p => p.join(",")).join(" "), fill: "none", stroke: "var(--in-primary)", "stroke-width": "1.6", "vector-effect": "non-scaling-stroke", "stroke-linejoin": "round", "stroke-linecap": "round"}));
      el.appendChild(svg);
    } else if (k === "barchart") { const mx = Math.max(...d, 0) || 1, n = d.length, W = 100, H = 50, bw = W / n;
      const svg = sv("svg", {viewBox: "0 0 " + W + " " + H, preserveAspectRatio: "none"});
      d.forEach((y, i) => { const h = Math.max(0, (y / mx) * H); const r = sv("rect", {x: i * bw + bw * 0.15, y: H - h, width: bw * 0.7, height: h, rx: 1.2, fill: PAL[i % PAL.length]}); const t = sv("title", {}); t.textContent = (lb[i] || i + 1) + ": " + y; r.appendChild(t); svg.appendChild(r);
      });
      const plot = mk("div", "bc-plot"); plot.appendChild(svg);
      if (el.dataset.showValues) d.forEach((y, i) => { const t = mk("span", "bc-val", String(Math.round(y * 100) / 100)); t.style.left = ((i + 0.5) / n * 100) + "%"; t.style.bottom = "calc(" + (Math.max(0, y) / mx * 100) + "% + 2px)"; plot.appendChild(t); });
      el.appendChild(plot);
      if (lb.length) { const row = mk("div", "bc-labels"); d.forEach((_, i) => row.appendChild(mk("span", "", lb[i] || ""))); el.appendChild(row); }
    } else if (k === "donut") { const tot = d.reduce((a, b) => a + Math.max(0, b), 0) || 1; let acc = 0, stops = [];
      d.forEach((y, i) => { const a = acc / tot * 100; acc += Math.max(0, y); stops.push(PAL[i % PAL.length] + " " + a + "% " + (acc / tot * 100) + "%"); });
      el.style.background = "conic-gradient(" + stops.join(",") + ")";
      if (lb.length) { const lg = mk("div", "in-legend"); lb.forEach((t, i) => { const s = mk("span", ""); const sw = mk("i", ""); sw.style.background = PAL[i % PAL.length]; s.append(sw, t + " " + Math.round((d[i] || 0) / tot * 100) + "%"); lg.appendChild(s); }); el.appendChild(lg); el.style.height = "auto"; el.style.borderRadius = "0"; el.style.background = ""; const hole = mk("div", "in-donut"); hole.style.background = "conic-gradient(" + stops.join(",") + ")"; el.prepend(hole); }
    }
  }
  function renderStat(el) { const d = el.dataset; el.replaceChildren(); el.appendChild(mk("div", "sl", d.sl || "")); el.appendChild(mk("div", "sv", d.sv == null ? "" : d.sv));
    if (d.sd) { const t = /^\s*-/.test(d.sd) || d.sdTrend === "down" ? "down" : "up"; el.appendChild(mk("div", "sd " + t, (t === "up" && !/^\s*[+↑]/.test(d.sd) ? "↑ " : t === "down" && !/^\s*[-↓]/.test(d.sd) ? "↓ " : "") + d.sd)); } }
  function renderRing(el) { const v = Math.max(0, Math.min(100, Number(el.dataset.rv) || 0)); el.style.setProperty("--p", v); el.replaceChildren(mk("span", "", el.dataset.rl != null ? el.dataset.rl : Math.round(v) + "%")); el.setAttribute("role", "progressbar"); el.setAttribute("aria-valuenow", Math.round(v)); }
  function renderTable(el) {
    const t = el._t || (el._t = {sort: -1, dir: 1, page: 0});
    const cols = (() => { try { return JSON.parse(el.dataset.cols || "[]"); } catch (e) { return []; } })(), rows0 = (() => { try { return JSON.parse(el.dataset.rows || "[]"); } catch (e) { return []; } })();
    const q = (el.dataset.q || "").toLowerCase(), ps = Math.trunc(Number(el.dataset.ps) || 0);
    let rows = rows0.filter(r => !q || r.some(c => String(c).toLowerCase().includes(q)));
    if (t.sort >= 0) rows = rows.slice().sort((a, b) => { const x = a[t.sort], y = b[t.sort], nx = typeof x === "number" && typeof y === "number"; return (nx ? x - y : String(x).localeCompare(String(y), undefined, {numeric: true})) * t.dir; });
    const pages = ps ? Math.max(1, Math.ceil(rows.length / ps)) : 1; if (t.page >= pages) t.page = pages - 1;
    const shown = ps ? rows.slice(t.page * ps, t.page * ps + ps) : rows;
    el.replaceChildren(); const tb = mk("table"), th = mk("thead"), hr = mk("tr");
    cols.forEach((c, i) => { const h = mk("th", "", String(c)); h.scope = "col"; if (t.sort === i) h.setAttribute("aria-sort", t.dir > 0 ? "ascending" : "descending"); h.tabIndex = 0;
      const go = () => { if (t.sort === i) t.dir = -t.dir; else { t.sort = i; t.dir = 1; } renderTable(el); }; h.addEventListener("click", go); h.addEventListener("keydown", e => { if (e.key === "Enter" || e.key === " ") { e.preventDefault(); go(); } }); hr.appendChild(h); });
    th.appendChild(hr); tb.appendChild(th); const body = mk("tbody"); shown.forEach(r => { const tr = mk("tr"); cols.forEach((_, i) => tr.appendChild(mk("td", "", r[i] == null ? "" : String(r[i])))); body.appendChild(tr); }); tb.appendChild(body); el.appendChild(tb);
    if (!shown.length) el.appendChild(mk("div", "dt-empty", el.dataset.empty || "—"));
    if (ps) { const f = mk("div", "dt-foot"), info = mk("span", "", rows.length ? (t.page * ps + 1) + "–" + Math.min(rows.length, t.page * ps + ps) + " / " + rows.length : "0"), nav = mk("span");
      const pb = mk("button", "", "‹"), nb = mk("button", "", "›"); pb.type = nb.type = "button"; pb.disabled = t.page === 0; nb.disabled = t.page >= pages - 1; pb.setAttribute("aria-label", "prev"); nb.setAttribute("aria-label", "next");
      pb.addEventListener("click", () => { t.page--; renderTable(el); }); nb.addEventListener("click", () => { t.page++; renderTable(el); }); nav.append(pb, nb); f.append(info, nav); el.appendChild(f); }
  }
  function initDropdown(el) { if (el._dd) return; el._dd = 1; const pn = mk("div", "in-dd-panel"); Array.from(el.children).forEach(c => { if (c.tagName !== "SUMMARY") pn.appendChild(c); }); el.appendChild(pn); }
  // ---- Fx Media: Lightbox (تكبير بملء الشاشة مع تنقّل ومجموعات) ----
  let LB = null;
  const lbImg = el => el.tagName === "IMG" ? el : el.querySelector("img");
  const LBSEL = "[data-lightbox], .in-gallery img", lbG = x => x.dataset.lightbox || (x.closest(".in-gallery") ? "gal:" + (x.closest(".in-gallery").id || "") : "default");
  const lbList = g => Array.from(document.querySelectorAll(LBSEL)).filter(x => lbG(x) === g && lbImg(x) && x.getClientRects().length);
  function lbClose() { if (!LB) return; const { ov, back, onKey } = LB; document.removeEventListener("keydown", onKey, true); ov.remove(); document.documentElement.classList.remove("in-lb-lock"); LB = null; if (back && back.focus) try { back.focus({ preventScroll: true }); } catch (e) {} }
  function lbOpen(el) {
    const g = lbG(el), list = lbList(g); if (!list.length) return; lbClose();
    let i = Math.max(0, list.indexOf(el)); const rtl = getComputedStyle(el).direction === "rtl";
    const ov = mk("div", "in-lb"), im = mk("img", "in-lb-img"), cap = mk("div", "in-lb-cap"), cnt = mk("div", "in-lb-count"),
      x = mk("button", "in-lb-btn in-lb-x", "×"), dl = mk("a", "in-lb-btn in-lb-dl", "⭳"), lf = mk("button", "in-lb-btn in-lb-l", "‹"), rt = mk("button", "in-lb-btn in-lb-r", "›");
    ov.setAttribute("role", "dialog"); ov.setAttribute("aria-modal", "true"); ov.setAttribute("aria-label", "Image viewer");
    [x, lf, rt].forEach(b => { b.type = "button"; }); x.setAttribute("aria-label", "Close"); lf.setAttribute("aria-label", rtl ? "Next" : "Previous"); rt.setAttribute("aria-label", rtl ? "Previous" : "Next");
    im.draggable = false; dl.setAttribute("aria-label", "Download"); dl.setAttribute("download", ""); ov.append(im, cap, cnt, x, dl, lf, rt); document.body.appendChild(ov); document.documentElement.classList.add("in-lb-lock");
    const show = k => { i = (k + list.length) % list.length; const t = lbImg(list[i]); im.classList.remove("is-zoom"); im.style.transformOrigin = ""; im.style.removeProperty("--tx"); im.style.removeProperty("--ty"); im.src = t.currentSrc || t.src; dl.href = im.src; im.alt = t.alt || ""; cap.textContent = t.alt || "";
      cnt.textContent = list.length > 1 ? (i + 1) + " / " + list.length : ""; lf.hidden = rt.hidden = list.length < 2;
      [i + 1, i - 1].forEach(j => { const n = lbImg(list[(j + list.length) % list.length]); if (n) { const p = new Image(); p.src = n.currentSrc || n.src; } }); };
    const step = d => show(i + d), dirNext = rtl ? -1 : 1;
    const onKey = e => {
      if (e.key === "Escape") { e.preventDefault(); lbClose(); }
      else if (e.key === "ArrowRight") { e.preventDefault(); step(dirNext); } else if (e.key === "ArrowLeft") { e.preventDefault(); step(-dirNext); }
      else if (e.key === "Tab") { const f = [x, dl, lf, rt].filter(b => !b.hidden), k = f.indexOf(document.activeElement); e.preventDefault(); f[(k + (e.shiftKey ? -1 : 1) + f.length) % f.length].focus(); } };
    document.addEventListener("keydown", onKey, true);
    x.addEventListener("click", lbClose); lf.addEventListener("click", () => step(-dirNext)); rt.addEventListener("click", () => step(dirNext));
    ov.addEventListener("click", e => { if (e.target === ov || e.target === cap) lbClose(); });
    let pan = null, moved = 0;
    im.addEventListener("pointerdown", e => { if (!im.classList.contains("is-zoom")) return; e.stopPropagation(); pan = { x: e.clientX, y: e.clientY, tx: parseFloat(im.style.getPropertyValue("--tx")) || 0, ty: parseFloat(im.style.getPropertyValue("--ty")) || 0 }; moved = 0; try { im.setPointerCapture(e.pointerId); } catch (x) {} im.classList.add("is-drag"); });
    im.addEventListener("pointermove", e => { if (!pan) return; const dx = e.clientX - pan.x, dy = e.clientY - pan.y; moved = Math.max(moved, Math.abs(dx) + Math.abs(dy)); im.style.setProperty("--tx", (pan.tx + dx / 2) + "px"); im.style.setProperty("--ty", (pan.ty + dy / 2) + "px"); });
    const panEnd = () => { pan = null; im.classList.remove("is-drag"); }; im.addEventListener("pointerup", panEnd); im.addEventListener("pointercancel", panEnd);
    im.addEventListener("click", e => { if (moved > 4) { moved = 0; return; } const r = im.getBoundingClientRect(); if (!im.classList.contains("is-zoom")) im.style.transformOrigin = ((e.clientX - r.left) / r.width * 100) + "% " + ((e.clientY - r.top) / r.height * 100) + "%"; else { im.style.removeProperty("--tx"); im.style.removeProperty("--ty"); } im.classList.toggle("is-zoom"); });
    let sx = null; ov.addEventListener("pointerdown", e => { sx = e.clientX; }); ov.addEventListener("pointerup", e => { if (sx != null && !im.classList.contains("is-zoom") && Math.abs(e.clientX - sx) > 60 && list.length > 1) step(e.clientX < sx ? dirNext : -dirNext); sx = null; });
    LB = { ov, back: document.activeElement, onKey }; show(i); x.focus({ preventScroll: true });
  }
  function lbInstall() {
    if (window.__inLb) return; window.__inLb = 1; document.querySelectorAll(".in-gallery img").forEach(i => { if (!i.hasAttribute("tabindex")) i.tabIndex = 0; });
    document.addEventListener("click", e => { const t = e.target.closest && e.target.closest(LBSEL); if (!t || e.defaultPrevented) return; e.preventDefault(); lbOpen(t); });
    document.addEventListener("keydown", e => { if ((e.key === "Enter" || e.key === " ") && e.target.matches && e.target.matches(LBSEL) && !LB) { e.preventDefault(); lbOpen(e.target); } });
  }
  // ---- Fx Media: مقارنة قبل/بعد (مقبض يُسحب أو يُحرَّك بالأسهم) ----
  function renderCompare(el) {
    const d = el.dataset; if (!d.cmpBefore && !d.cmpAfter) return;
    if (!el._cmp) {
      el._cmp = 1; el.setAttribute("dir", "ltr");
      const a = mk("img", "in-cmp-img"), b = mk("img", "in-cmp-img in-cmp-top"), h = mk("div", "in-cmp-handle"), kn = mk("div", "in-cmp-knob", "↔"), lb = mk("span", "in-cmp-lab in-cmp-lab-b"), la = mk("span", "in-cmp-lab in-cmp-lab-a");
      a.alt = b.alt = ""; a.draggable = b.draggable = false; h.setAttribute("role", "slider"); h.tabIndex = 0; h.setAttribute("aria-valuemin", "0"); h.setAttribute("aria-valuemax", "100"); h.appendChild(kn);
      el.append(a, b, lb, la, h); el._cmpN = { a, b, h, lb, la };
      const set = p => { p = Math.max(0, Math.min(100, Number(p) || 0)); el.style.setProperty("--cmp", p + "%"); h.setAttribute("aria-valuenow", Math.round(p)); el._cmpP = p; };
      el._cmpSet = set; set(d.cmpSplit == null || d.cmpSplit === "" ? 50 : d.cmpSplit);
      const at = e => { const r = el.getBoundingClientRect(); return r.width ? (e.clientX - r.left) / r.width * 100 : 50; };
      el.addEventListener("pointerdown", e => { if (e.button) return; try { el.setPointerCapture(e.pointerId); } catch (x) {} el._cmpDrag = 1; set(at(e)); h.focus({ preventScroll: true }); });
      el.addEventListener("pointermove", e => { if (el._cmpDrag) set(at(e)); });
      const end = () => { el._cmpDrag = 0; }; el.addEventListener("pointerup", end); el.addEventListener("pointercancel", end);
      h.addEventListener("keydown", e => { const s = e.shiftKey ? 10 : 2; let p = el._cmpP;
        if (e.key === "ArrowLeft" || e.key === "ArrowDown") p -= s; else if (e.key === "ArrowRight" || e.key === "ArrowUp") p += s; else if (e.key === "Home") p = 0; else if (e.key === "End") p = 100; else return; e.preventDefault(); set(p); });
    }
    const n = el._cmpN; n.b.src = d.cmpBefore || ""; n.a.src = d.cmpAfter || "";
    n.lb.textContent = d.cmpBeforeLabel || ""; n.la.textContent = d.cmpAfterLabel || ""; n.lb.hidden = !n.lb.textContent; n.la.hidden = !n.la.textContent;
    n.h.setAttribute("aria-label", d.cmpAlt || "Before / after comparison");
  }
  // ---- Fx Media: بطاقة رابط (LinkCard) — آمنة، تتعرّف على YouTube/Vimeo، تشغيل داخلي اختياري، مشاركة/نسخ ----
  function lcInfo(raw) {
    let u; try { u = new URL(String(raw), location.href); } catch (e) { return null; }
    if (!/^(https?:|mailto:|tel:)$/.test(u.protocol)) return null;
    const h = u.hostname.replace(/^www\./, ""); let prov = "", id = "";
    if (/^(m\.)?youtube\.com$/.test(h)) { if (u.pathname === "/watch") id = u.searchParams.get("v") || ""; else { const m = /^\/(shorts|embed|live)\/([\w-]{6,20})/.exec(u.pathname); if (m) id = m[2]; } prov = id ? "YouTube" : ""; }
    else if (h === "youtu.be") { id = u.pathname.slice(1).split("/")[0]; prov = id ? "YouTube" : ""; }
    else if (h === "vimeo.com") { const m = /^\/(\d{5,12})/.exec(u.pathname); if (m) { id = m[1]; prov = "Vimeo"; } }
    if (prov && !/^[\w-]+$/.test(id)) prov = "";
    const embed = prov === "YouTube" ? "https://www.youtube-nocookie.com/embed/" + id + "?autoplay=1&rel=0" : prov === "Vimeo" ? "https://player.vimeo.com/video/" + id + "?autoplay=1" : "";
    return { href: u.href, host: u.protocol === "http:" || u.protocol === "https:" ? h : u.protocol.slice(0, -1), prov, embed, web: /^https?:$/.test(u.protocol) };
  }
  function renderLinkCard(el) {
    const d = el.dataset, info = lcInfo(d.lcHref || ""); el.textContent = ""; el._lc = 1;
    const title = d.lcTitle || (info ? info.host : d.lcHref || ""), body = mk("div", "in-lc-body");
    const media = d.lcImage ? mk("img", "in-lc-img") : null;
    if (media) { media.src = d.lcImage; media.alt = ""; media.loading = "lazy"; media.decoding = "async"; }
    const site = mk("span", "in-lc-site", info ? (info.prov ? info.prov + " · " + info.host : info.host) : ""), t = mk("strong", "in-lc-title", title), ds = mk("span", "in-lc-desc", d.lcDesc || "");
    body.append(site, t, ds); ds.hidden = !d.lcDesc; site.hidden = !info;
    let main;
    if (info) { main = mk("a", "in-lc-main"); main.href = info.href; if (info.web) { main.target = "_blank"; main.rel = "noopener noreferrer"; } }
    else main = mk("div", "in-lc-main");
    if (media) { const w = mk("span", "in-lc-media"); w.appendChild(media); if (info && info.prov) w.appendChild(mk("span", "in-lc-play", "▶")); main.appendChild(w); }
    main.appendChild(body); el.appendChild(main);
    if (!info) return;
    if (d.lcEmbed && info.embed && media) {
      const w = main.querySelector(".in-lc-media");
      main.addEventListener("click", e => { if (!e.target.closest(".in-lc-media") || el._lcOn) return; e.preventDefault(); el._lcOn = 1;
        const f = document.createElement("iframe"); f.src = info.embed; f.className = "in-lc-frame"; f.title = title; f.loading = "lazy"; f.referrerPolicy = "strict-origin-when-cross-origin";
        f.allow = "autoplay; fullscreen; picture-in-picture; encrypted-media"; f.setAttribute("allowfullscreen", ""); f.setAttribute("sandbox", "allow-scripts allow-same-origin allow-presentation allow-popups");
        w.textContent = ""; w.appendChild(f); });
    }
    const act = mk("button", "in-lc-act", "⤴"); act.type = "button"; act.setAttribute("aria-label", "Share link");
    act.addEventListener("click", async () => { const ok = () => { act.textContent = "✓"; setTimeout(() => { act.textContent = "⤴"; }, 1400); };
      try { if (navigator.share) { await navigator.share({ title, url: info.href }); return; } await navigator.clipboard.writeText(info.href); ok(); } catch (e) { if (e && e.name !== "AbortError") { try { await navigator.clipboard.writeText(info.href); ok(); } catch (x) {} } } });
    el.appendChild(act);
  }
  // ---- Fx Media: Gallery (شبكة صور بمعرض مدمج) ----
  function renderGallery(el) {
    const d = el.dataset; if (d.galImages == null) return;
    const urls = d.galImages.split(d.galImages.includes("|") ? "|" : ",").map(x => x.trim()).filter(Boolean), caps = (d.galCaptions || "").split("|"); el.textContent = "";
    urls.forEach((u, i) => { const im = mk("img", "in-gal-img"); im.src = u; im.alt = (caps[i] || "").trim(); im.loading = "lazy"; im.decoding = "async"; im.tabIndex = 0; el.appendChild(im); });
    lbInstall();
  }
  // ---- Fx Media: AudioPlayer (واجهة مخصّصة: تشغيل · بحث · ±10/30ث · سرعة · وسائط النظام) ----
  const AU = new Set(), SPEEDS = [1, 1.25, 1.5, 2, 0.75];
  const fmtT = s => { s = Math.max(0, Math.floor(s || 0)); return Math.floor(s / 60) + ":" + String(s % 60).padStart(2, "0"); };
  function auOk(raw) { raw = String(raw || ""); if (/^data:audio\//i.test(raw)) return raw; try { const u = new URL(raw, location.href); return /^(https?:|blob:)$/.test(u.protocol) ? u.href : null; } catch (e) { return null; } }
  function renderAudio(el) {
    const d = el.dataset; if (!d.auSrc && !el._au) return;
    if (!el._au) {
      el._au = 1; el.setAttribute("role", "group");
      const a = document.createElement("audio"); a.preload = "metadata";
      const cv = mk("img", "in-au-cover"), meta = mk("div", "in-au-meta"), tt = mk("strong", "in-au-title"), ar = mk("span", "in-au-artist"), er = mk("span", "in-au-err"),
        top = mk("div", "in-au-top"), bar = mk("div", "in-au-bar"), pl = mk("button", "in-au-btn in-au-play", "▶"), bk = mk("button", "in-au-btn in-au-skip", "-10"), fw = mk("button", "in-au-btn in-au-skip", "+30"),
        sp = mk("button", "in-au-btn in-au-speed", "1×"), rg = mk("input", "in-au-seek"), tm = mk("span", "in-au-time", "0:00 / 0:00");
      [pl, bk, fw, sp].forEach(b => { b.type = "button"; }); pl.setAttribute("aria-label", "Play"); bk.setAttribute("aria-label", "Back 10 seconds"); fw.setAttribute("aria-label", "Forward 30 seconds"); sp.setAttribute("aria-label", "Playback speed");
      rg.type = "range"; rg.min = 0; rg.max = 1000; rg.step = 1; rg.value = 0; rg.setAttribute("aria-label", "Seek"); rg.setAttribute("dir", "ltr"); tm.setAttribute("dir", "ltr"); er.hidden = true; er.textContent = "Audio unavailable"; cv.alt = ""; cv.hidden = true;
      meta.append(tt, ar); top.append(cv, meta); bar.append(pl, bk, rg, tm, fw, sp); el.append(top, bar, er, a); el._auN = { a, cv, tt, ar, er, pl, rg, tm, sp };
      const upd = () => { const dur = isFinite(a.duration) ? a.duration : 0; tm.textContent = fmtT(a.currentTime) + " / " + fmtT(dur); if (!el._auDrag) rg.value = dur ? a.currentTime / dur * 1000 : 0; rg.style.setProperty("--pct", (rg.value / 10) + "%"); rg.setAttribute("aria-valuetext", tm.textContent); };
      const ms = navigator.mediaSession;
      a.addEventListener("play", () => { AU.forEach(o => { if (o !== a) o.pause(); }); AU.add(a); pl.textContent = "❚❚"; pl.setAttribute("aria-label", "Pause"); el.classList.add("is-playing");
        if (ms && window.MediaMetadata) { try { ms.metadata = new MediaMetadata({ title: d.auTitle || "", artist: d.auArtist || "", artwork: d.auCover ? [{ src: d.auCover }] : [] }); ms.setActionHandler("play", () => a.play()); ms.setActionHandler("pause", () => a.pause());
          ms.setActionHandler("seekbackward", () => { a.currentTime = Math.max(0, a.currentTime - 10); }); ms.setActionHandler("seekforward", () => { a.currentTime = Math.min(a.duration || 0, a.currentTime + 30); }); } catch (e) {} } });
      const stop = () => { pl.textContent = "▶"; pl.setAttribute("aria-label", "Play"); el.classList.remove("is-playing"); };
      a.addEventListener("pause", stop); a.addEventListener("ended", () => { stop(); upd(); }); ["timeupdate", "loadedmetadata", "durationchange"].forEach(ev => a.addEventListener(ev, upd));
      a.addEventListener("error", () => { el.classList.add("is-error"); er.hidden = false; });
      pl.addEventListener("click", () => { if (a.paused) a.play().catch(() => { el.classList.add("is-error"); er.hidden = false; }); else a.pause(); });
      bk.addEventListener("click", () => { a.currentTime = Math.max(0, a.currentTime - 10); }); fw.addEventListener("click", () => { a.currentTime = Math.min(a.duration || 0, a.currentTime + 30); });
      sp.addEventListener("click", () => { a.playbackRate = SPEEDS[(SPEEDS.indexOf(a.playbackRate) + 1) % SPEEDS.length]; sp.textContent = a.playbackRate + "×"; });
      rg.addEventListener("input", () => { el._auDrag = 1; if (isFinite(a.duration)) a.currentTime = rg.value / 1000 * a.duration; upd(); }); rg.addEventListener("change", () => { el._auDrag = 0; });
      upd();
    }
    const n = el._auN, ok = auOk(d.auSrc);
    if (ok) { if (n.a.getAttribute("src") !== ok) { n.a.src = ok; el.classList.remove("is-error"); n.er.hidden = true; } } else if (d.auSrc) { el.classList.add("is-error"); n.er.hidden = false; }
    n.tt.textContent = d.auTitle || ""; n.ar.textContent = d.auArtist || ""; n.ar.hidden = !d.auArtist;
    if (d.auCover) { n.cv.src = d.auCover; n.cv.hidden = false; } else n.cv.hidden = true;
  }
  // ---- Fx Media: duotone / parallax ----
  const DUO = { n: 0 }, PX = new Set(); let pxOn = 0, pxRaf = 0;
  function pxTick() { if (pxRaf) return; pxRaf = requestAnimationFrame(() => { pxRaf = 0; const vh = innerHeight;
    PX.forEach(el => { if (!el.isConnected) { PX.delete(el); return; } const r = el.getBoundingClientRect(); if (r.bottom < -100 || r.top > vh + 100) return; const off = ((r.top + r.height / 2) - vh / 2) * -0.12; el.style.translate = "0 " + off.toFixed(1) + "px"; }); }); }
  function pxInstall() { if (pxOn) return; pxOn = 1; addEventListener("scroll", pxTick, { passive: true }); addEventListener("resize", pxTick); }
  // ---- Fx Media: Slideshow (تلاشٍ متقاطع · نقاط · أسهم · سحب · لوحة مفاتيح · إيقاف عند التحويم) ----
  function renderSlides(el) {
    const d = el.dataset; if (d.galImages == null) return;
    const urls = d.galImages.split(d.galImages.includes("|") ? "|" : ",").map(x => x.trim()).filter(Boolean), caps = (d.galCaptions || "").split("|").map(x => x.trim());
    if (el._ssT) clearInterval(el._ssT); el.textContent = ""; el.classList.add("in-ss"); el.setAttribute("role", "region"); el.setAttribute("aria-roledescription", "carousel"); el.tabIndex = 0;
    const slides = urls.map((u, k) => { const s = mk("figure", "in-ss-slide"), im = mk("img"); im.src = u; im.alt = caps[k] || ""; im.draggable = false; if (k) im.loading = "lazy"; s.appendChild(im); if (caps[k]) s.appendChild(mk("figcaption", "in-ss-cap", caps[k])); el.appendChild(s); return s; });
    if (!slides.length) return;
    const many = slides.length > 1, prev = mk("button", "in-ss-btn in-ss-prev", "‹"), next = mk("button", "in-ss-btn in-ss-next", "›"), dots = mk("div", "in-ss-dots");
    const db = slides.map((s, k) => { const b = mk("button", "in-ss-dot"); b.type = "button"; b.setAttribute("aria-label", "Slide " + (k + 1)); b.addEventListener("click", () => go(k, true)); dots.appendChild(b); return b; });
    [prev, next].forEach(b => { b.type = "button"; }); prev.setAttribute("aria-label", "Previous slide"); next.setAttribute("aria-label", "Next slide");
    let i = 0, paused = false; const rtl = () => getComputedStyle(el).direction === "rtl";
    const go = (k, user) => { i = (k + slides.length) % slides.length; slides.forEach((s, j) => { s.classList.toggle("is-active", j === i); s.setAttribute("aria-hidden", j === i ? "false" : "true"); }); db.forEach((b, j) => b.setAttribute("aria-current", j === i ? "true" : "false")); if (user) el._ssUser = 1; };
    prev.addEventListener("click", () => go(i + (rtl() ? 1 : -1), true)); next.addEventListener("click", () => go(i + (rtl() ? -1 : 1), true));
    if (many) el.append(prev, next, dots); go(0);
    el.addEventListener("keydown", e => { if (e.key === "ArrowRight") { e.preventDefault(); go(i + (rtl() ? -1 : 1), true); } else if (e.key === "ArrowLeft") { e.preventDefault(); go(i + (rtl() ? 1 : -1), true); } });
    let sx = null; el.addEventListener("pointerdown", e => { sx = e.clientX; }); el.addEventListener("pointerup", e => { if (sx != null && many && Math.abs(e.clientX - sx) > 50) go(i + ((e.clientX < sx) !== rtl() ? 1 : -1), true); sx = null; });
    const iv = d.ssInterval === undefined ? 4500 : Number(d.ssInterval), still = matchMedia("(prefers-reduced-motion: reduce)").matches;
    el.setAttribute("aria-live", iv > 0 && !still ? "off" : "polite");
    if (many && iv > 0 && !still) { ["pointerenter", "focusin"].forEach(ev => el.addEventListener(ev, () => { paused = true; })); ["pointerleave", "focusout"].forEach(ev => el.addEventListener(ev, () => { paused = false; }));
      el._ssT = setInterval(() => { if (!el.isConnected) { clearInterval(el._ssT); return; } if (!paused && !document.hidden) go(i + 1); }, iv); }
  }
  function initMarquee(el) { if (el._mq) return; el._mq = 1; const tr = mk("div", "in-marquee-track"); while (el.firstChild) tr.appendChild(el.firstChild); const cl = tr.cloneNode(true); cl.setAttribute("aria-hidden", "true"); el.append(tr, cl); }
  const fmtN = (n, d) => new Intl.NumberFormat(undefined, {minimumFractionDigits: d, maximumFractionDigits: d}).format(n);
  function countTo(el, to) {
    const d = el.dataset, from = Number(d.cur) || 0, dur = Number(d.animDur) || 800;
    const set = n => { el.textContent = (d.cpre || "") + fmtN(n, Math.max(0, Math.trunc(Number(d.cdec) || 0))) + (d.csuf || ""); };
    if (REDUCED() || from === to) { d.cur = to; set(to); return; }
    cancelAnimationFrame(el._cf); const t0 = performance.now();
    const step = now => { const k = Math.min(1, (now - t0) / dur), e = 1 - Math.pow(1 - k, 3); const n = from + (to - from) * e; d.cur = n; set(n); if (k < 1) el._cf = requestAnimationFrame(step); else { d.cur = to; set(to); } };
    el._cf = requestAnimationFrame(step);
  }
  const FALLBACK = (el, key, v) => { el.dataset["in" + key.replace(/(^|_)(\w)/g, (m, a, b) => b.toUpperCase())] = v; };

  // ---- Pro 2: خصائص تتشارك أسماءها مع قديمة → تُوجَّه حسب نوع العنصر ----
  const wrapK = (name, kn, fn) => { const o = P[name]; P[name] = (el, v) => kind(el) === kn ? fn(el, v) : (o || ((e, x) => FALLBACK(e, name, x)))(el, v); };
  wrapK("label", "stat", (el, v) => { el.dataset.sl = v == null ? "" : v; renderStat(el); });
  wrapK("value", "stat", (el, v) => { el.dataset.sv = v == null ? "" : v; renderStat(el); });
  wrapK("value", "progressring", (el, v) => { el.dataset.rv = num(v) || 0; renderRing(el); });
  wrapK("label", "progressring", (el, v) => { el.dataset.rl = v == null ? "" : v; renderRing(el); });
  wrapK("columns", "datatable", (el, v) => { el.dataset.cols = JSON.stringify(typeof v === "string" ? v.split(",").map(x => x.trim()) : (v || [])); renderTable(el); });
  wrapK("rows", "datatable", (el, v) => { el.dataset.rows = JSON.stringify(v || []); renderTable(el); });
  wrapK("href", "linkcard", (el, v) => { el.dataset.lcHref = v; renderLinkCard(el); });
  wrapK("src", "audioplayer", (el, v) => { el.dataset.auSrc = v; renderAudio(el); });
  wrapK("filter", "datatable", (el, v) => { el.dataset.q = v == null ? "" : String(v); if (el._t) el._t.page = 0; renderTable(el); });
  wrapK("title", "dropdown", (el, v) => { let sm = el.querySelector(":scope>summary"); if (!sm) { sm = mk("summary", ""); el.prepend(sm); } sm.textContent = v == null ? "" : String(v); });
  const _open = P.open; P.open = (el, v) => { _open(el, v); if (kind(el) === "dialog" && truthy(v)) { if (!el.hasAttribute("tabindex")) el.tabIndex = -1; setTimeout(() => { try { el.focus({preventScroll: true}); } catch (e) {} }, 0); } };

  function state(init) {
    const raw = Object.assign({}, init); let queued = false;
    const flush = () => { queued = false; run(); };
    const px_ = new Proxy(raw, {
      get: (t, k) => t[k],
      set: (t, k, v) => { if (!Object.is(t[k], v)) { t[k] = v; if (!queued) { queued = true; queueMicrotask(flush); } } return true; }
    });
    kick = () => { if (!queued) { queued = true; queueMicrotask(flush); } };
    state.proxy = px_; state.raw = raw; return px_;
  }
  function actions(S) {
    const num0 = v => Number(v) || 0;
    const flag = val => c => { S[c] = val; };
    return {
      increment: (c, n = 1) => { S[c] = num0(S[c]) + num0(n); }, decrement: (c, n = 1) => { S[c] = num0(S[c]) - num0(n); },
      toggle: c => { S[c] = !truthy(S[c]); }, set: (c, v) => { S[c] = v; }, seek: (c, v) => { S[c] = num0(v); }, scrollTo: (c, v) => { S[c] = num0(v); },
      show: flag(true), hide: flag(false), enable: flag(true), disable: flag(false), select: flag(true), unselect: flag(false),
      focus: flag(true), blur: flag(false), reset: (c, d) => { S[c] = d !== undefined ? d : (typeof S[c] === "number" ? 0 : ""); },
      submit: c => { S[c + "_submitted"] = true; }, multiply: (c, n = 2) => { S[c] = num0(S[c]) * num0(n); }, negate: c => { S[c] = -num0(S[c]); },
      swap: (a, b) => { const t = S[a]; S[a] = S[b]; S[b] = t; }, copy: (d, s) => { S[d] = S[s]; },
      cycle: (c, ...vs) => { const i = vs.findIndex(v => String(v) === String(S[c])); S[c] = vs[(i + 1) % vs.length]; },
      clamp: (c, lo, hi) => { if (lo > hi) [lo, hi] = [hi, lo]; S[c] = Math.min(hi, Math.max(lo, num0(S[c]))); },
      append: (c, t) => { S[c] = String(S[c] == null ? "" : S[c]) + t; }, backspace: c => { S[c] = Array.from(String(S[c] || "")).slice(0, -1).join(""); },
      toast: (m, ms = 2600) => { let h = document.getElementById("in-toasts"); if (!h) { h = mk("div", "in-toasts"); h.id = "in-toasts"; h.setAttribute("role", "status"); h.setAttribute("aria-live", "polite"); document.body.appendChild(h); }
        const t = mk("div", "in-toast", m == null ? "" : String(m)); h.appendChild(t); setTimeout(() => t.remove(), Math.max(300, num0(ms))); },
      copyText: t => { try { navigator.clipboard.writeText(String(t == null ? "" : t)).catch(() => {}); } catch (e) {} },
      openUrl: (u, t = "_blank") => { window.open(String(u), t, "noopener"); }, scrollTop: () => { window.scrollTo({top: 0, behavior: "smooth"}); },
      share: (t, x, u) => { if (navigator.share) navigator.share({title: t, text: x, url: u}).catch(() => {}); else if (u) navigator.clipboard && navigator.clipboard.writeText(String(u)).catch(() => {}); },
      setTheme: m => theme.set(m), toggleTheme: () => theme.toggle(),
      navigate: p => route.go(p), back: () => history.back(),
      downloadText: (name, text, mime) => { const a = document.createElement("a"), u = URL.createObjectURL(new Blob([text == null ? "" : String(text)], {type: mime || "text/plain;charset=utf-8"})); a.href = u; a.download = String(name || "download.txt"); document.body.appendChild(a); a.click(); a.remove(); setTimeout(() => URL.revokeObjectURL(u), 1000); },
      installApp: () => { if (deferredInstall) { deferredInstall.prompt(); deferredInstall = null; } },
      seq: () => {}
    };
  }
  const natives = {
    len: v => v == null ? 0 : v.length !== undefined ? v.length : Object.keys(v).length, str: v => v == null ? "" : String(v), num: v => Number(v), int: v => Math.trunc(Number(v)),
    upper: v => String(v).toUpperCase(), lower: v => String(v).toLowerCase(), trim: v => String(v).trim(),
    round: (v, d = 0) => { const m = Math.pow(10, d); return Math.round(v * m) / m; }, floor: Math.floor, ceil: Math.ceil, abs: Math.abs,
    min: (...a) => Math.min(...a.flat()), max: (...a) => Math.max(...a.flat()), sum: a => a.reduce((x, y) => x + y, 0),
    sqrt: Math.sqrt, pow: Math.pow, sin: Math.sin, cos: Math.cos, tan: Math.tan, random: () => Math.random(),
    contains: (h, n) => h != null && h.includes(n), join: (a, s = "") => a.join(s), split: (s, d = "") => String(s).split(d),
    keys: o => Object.keys(o), values: o => Object.values(o), range: (a, b, s = 1) => { if (b === undefined) { b = a; a = 0; } const r = []; for (let i = a; s > 0 ? i < b : i > b; i += s) r.push(i); return r; },
    push: (a, v) => { a.push(v); return a; }, reverse: a => a.slice().reverse(), now: () => Date.now(), time: () => Date.now() / 1000,
    startsWith: (s, p) => String(s).startsWith(p), endsWith: (s, p) => String(s).endsWith(p), replace: (s, a, b) => String(s).split(a).join(b),
    isNil: v => v == null, typeof: v => v === null ? "nil" : Array.isArray(v) ? "array" : typeof v, clamp: (v, lo, hi) => Math.min(hi, Math.max(lo, v)),
    print: (...a) => console.log(...a),
    substr: (s, st, n) => { const a = Array.from(String(s)); return (n === undefined ? a.slice(st) : a.slice(st, st + n)).join(""); },
    indexOf: (s, x) => String(s).indexOf(x), repeat: (s, n) => String(s).repeat(Math.max(0, n)),
    capitalize: s => { s = String(s); return s.charAt(0).toUpperCase() + s.slice(1); },
    removeAt: (a, i) => { if (Array.isArray(a) && i >= 0 && i < a.length) a.splice(i, 1); return a; },
    iter: v => typeof v === "number" ? Array.from({length: v}, (_, i) => i) : typeof v === "string" ? Array.from(v) : Array.isArray(v) ? v : Object.keys(v || {}),
    copyOf: (a, b) => a !== b && JSON.stringify(a) === JSON.stringify(b),
    method: (o, m, ...a) => { if (o == null) throw new TypeError("nil." + m + "()"); const f = o[m]; if (typeof f === "function") return f.apply(o, a);
      const alias = {append: "push", length: "length", upper: "toUpperCase", lower: "toLowerCase", trim: "trim", has: "includes", contains: "includes"}[m];
      if (alias && typeof o[alias] === "function") return o[alias](...a); throw new TypeError("method " + m + " is not available on this value"); }
  };

  // نقل دوال indsin.* النقية (نماذج وألوان) من rin_indsin_rinlib.h / rin_indsin_validate.h
  const looksEmail = s => { const at = s.indexOf("@"); if (at <= 0 || s.indexOf("@", at + 1) >= 0 || /[\x00-\x20]/.test(s)) return false; const d = s.indexOf(".", at + 1); return d > at + 1 && d + 1 < s.length && !s.endsWith("."); };
  const looksPhone = s => { let n = 0; for (let i = 0; i < s.length; i++) { const c = s[i]; if (c >= "0" && c <= "9") n++; else if (!(c === " " || c === "-" || c === "(" || c === ")" || (c === "+" && i === 0))) return false; } return n >= 7 && n <= 15; };
  const looksUrl = s => /^https?:\/\/\S{3,}$/.test(s);
  const looksNumber = s => /^[+-]?(\d+\.?\d*|\.\d+)$/.test(s);
  const looksDate = s => { if (!/^\d{4}-\d{2}-\d{2}$/.test(s)) return false; const [y, m, d] = s.split("-").map(Number); const dm = [31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31]; if (m < 1 || m > 12 || d < 1) return false; return d <= dm[m - 1] + (m === 2 && ((y % 4 === 0 && y % 100 !== 0) || y % 400 === 0) ? 1 : 0); };
  const looksTime = s => { if (!/^\d{2}:\d{2}(:\d{2})?$/.test(s)) return false; const [h, m, x] = s.split(":").map(Number); return h < 24 && m < 60 && (x || 0) < 60; };
  const pwScore = s => { s = String(s == null ? "" : s); if (!s) return 0; const lo = /[a-z]/.test(s), up = /[A-Z]/.test(s), dg = /[0-9]/.test(s), sy = /[^a-zA-Z0-9]/.test(s);
    const cl = lo + up + dg + sy; let pts = (s.length >= 8) + (s.length >= 12) + (cl >= 2) + (cl >= 3) + (cl >= 4); if (s.length < 6) pts = Math.min(pts, 1); return Math.min(4, pts); };
  const hexRgb = h => { h = String(h).replace("#", ""); if (h.length === 3) h = h.split("").map(c => c + c).join(""); return [0, 2, 4].map(i => parseInt(h.substr(i, 2), 16) || 0); };
  const lum = c => { const f = v => { v /= 255; return v <= .03928 ? v / 12.92 : Math.pow((v + .055) / 1.055, 2.4); }; return .2126 * f(c[0]) + .7152 * f(c[1]) + .0722 * f(c[2]); };
  const indsin = {
    isEmail: looksEmail, isPhone: looksPhone, isUrl: looksUrl, isNumber: looksNumber, passwordScore: pwScore,
    passwordLabel: s => s ? ["weak", "weak", "fair", "good", "strong"][pwScore(s)] : "empty",
    passwordTone: s => ["danger", "danger", "warning", "info", "success"][pwScore(s)],
    maskEmail: e => { e = String(e); const at = e.indexOf("@"); return at < 2 ? e : e[0] + "*".repeat(at - 1) + e.slice(at); },
    initials: n => String(n).split(/\s+/).filter(Boolean).slice(0, 3).map(w => Array.from(w)[0].toUpperCase()).join(""),
    slug: n => String(n).toLowerCase().replace(/[^a-z0-9\u0080-\uffff]+/g, "-").replace(/^-|-$/g, ""),
    fieldError: (k, v, lo, hi) => { v = String(v == null ? "" : v);
      if (k === "required") return v ? "" : "Required"; if (!v) return ""; if (k === "password") return v.length >= 6 ? "" : "At least 6 characters";
      if (k === "email") return looksEmail(v) ? "" : "Enter a valid email"; if (k === "phone" || k === "tel") return looksPhone(v) ? "" : "Enter a valid phone number";
      if (k === "url") return looksUrl(v) ? "" : "Enter a valid URL"; if (k === "date") return looksDate(v) ? "" : "Enter a valid date (YYYY-MM-DD)";
      if (k === "time") return looksTime(v) ? "" : "Enter a valid time (HH:MM)";
      if (k === "number") { if (!looksNumber(v)) return "Enter a valid number"; const n = Number(v); if (typeof lo === "number" && n < lo) return "Must be at least " + Math.trunc(lo); if (typeof hi === "number" && n > hi) return "Must be at most " + Math.trunc(hi); }
      return ""; },
    themeColor: r => "var(--in-" + r + ")", onColor: c => lum(hexRgb(c)) > .179 ? "#000000" : "#ffffff", isLight: c => lum(hexRgb(c)) > .179
  };


  // ======================================================================================================
  // حاويات الويب: container.storage (تخزين محلي دائم) و container.api (جلب في الخلفية + تحديث جزئي)
  //   • كل حاوية كائن تفاعلي عميق (Proxy): أي كتابة على حقل — حتى push داخل مصفوفة — تجدول إعادة تقييم الخصائص،
  //     و run() يكتب في الـ DOM فقط الخصائص التي تغيّرت قيمتها فعلاً ⇒ يتحدّث الجزء المرتبط بالحقل وحده.
  //   • كل ما يلمس المتصفح (localStorage/fetch) محاط بـ try/catch: وضع التصفح الخاص أو امتلاء الحصّة لا يكسران الصفحة.
  // ======================================================================================================
  let kick = () => {};
  const CT = {};   // سجل الحاويات: الاسم → الكائن التفاعلي (container.get/set وربط الحقول يستعملانه)
  const hasOwn = (o, k) => Object.prototype.hasOwnProperty.call(o, k);
  const clone = v => v === undefined ? undefined : JSON.parse(JSON.stringify(v));
  const DUR = {ms: 1, s: 1000, m: 60000, h: 3600000, d: 86400000, w: 604800000};
  // المدد في Rin أرقام بالميلي ثانية (30s ⇒ 30000)؛ ونقبل نصاً مثل "1h30m" أيضاً
  const dur = v => { if (v == null || v === false) return 0; if (typeof v === "number") return v > 0 ? v : 0;
    let t = 0, ok = false; String(v).replace(/(\d+(?:\.\d+)?)(ms|s|m|h|d|w)/g, (_, n, u) => { t += Number(n) * DUR[u]; ok = true; return ""; }); return ok ? t : (Number(v) > 0 ? Number(v) : 0); };
  const sameType = (d, v) => d === null || d === undefined || v === null || (Array.isArray(d) === Array.isArray(v) && typeof d === typeof v);
  const webStore = area => { try { const s = window[area], k = "__in_probe__"; s.setItem(k, "1"); s.removeItem(k); return s; } catch (e) { return null; } };

  // يبني كائناً تفاعلياً فوق raw: القراءة تعيد أبناء مُغلَّفين، والكتابة تستدعي onChange. الحقول غير المعرَّفة مرفوضة بتحذير.
  function makeContainer(name, raw, methods, onChange) {
    const cache = new WeakMap(), raws = new WeakMap();
    const unwrap = v => (v !== null && typeof v === "object" && raws.get(v)) || v;
    const wrap = v => { if (v === null || typeof v !== "object") return v; if (cache.has(v)) return cache.get(v);
      const p = new Proxy(v, deep); cache.set(v, p); raws.set(p, v); return p; };
    const deep = {
      get: (t, k, r) => { const v = Reflect.get(t, k, r); return typeof k === "symbol" || typeof v === "function" ? v : wrap(v); },
      set: (t, k, v) => { const u = unwrap(v); if (!Object.is(t[k], u)) { t[k] = u; onChange(); } return true; },
      deleteProperty: (t, k) => { if (k in t) { delete t[k]; onChange(); } return true; }
    };
    const top = new Proxy(raw, {
      get: (t, k) => hasOwn(t, k) ? wrap(t[k]) : (typeof k === "string" && hasOwn(methods, k) ? methods[k] : undefined),
      set: (t, k, v) => { if (!hasOwn(t, k)) { console.warn("[indsin] " + name + "." + String(k) + " غير معرَّف: أضف let " + String(k) + " داخل الحاوية"); return true; }
        const u = unwrap(v); if (!Object.is(t[k], u)) { t[k] = u; onChange(); } return true; },
      has: (t, k) => hasOwn(t, k) || hasOwn(methods, k),
      ownKeys: t => Reflect.ownKeys(t),
      getOwnPropertyDescriptor: (t, k) => Object.getOwnPropertyDescriptor(t, k)
    });
    CT[name] = top; return top;
  }

  // ---------------------------------------------------------------- container.storage
  //   store: "local" (الافتراضي، يبقى بعد إغلاق المتصفح) | "session" (حتى إغلاق التبويب) | "memory"
  //   storeKey: مفتاح التخزين (الافتراضي اسم الحاوية) · version: تغييره يُسقط البيانات القديمة (هجرة) · ttl: عمرها بالميلي ثانية
  //   sync: مزامنة التبويبات (حدث storage) — الافتراضي true
  function storage(name, fields, cfg) {
    cfg = cfg || {};
    const area = cfg.store === "session" ? "sessionStorage" : cfg.store === "memory" ? null : "localStorage";
    const st = area ? webStore(area) : null;
    const key = "rin:" + (cfg.storeKey || name), ver = cfg.version != null ? cfg.version : 1, ttl = dur(cfg.ttl);
    const defaults = clone(fields), raw = clone(fields);
    const info = {key, area: st ? area : "memory", restored: false, expired: false, error: area && !st ? "storage unavailable" : null, savedAt: 0};
    const read = () => { if (!st) return null; try { const s = st.getItem(key); return s ? JSON.parse(s) : null; } catch (e) { info.error = String(e); return null; } };
    const apply = rec => {
      if (!rec || typeof rec !== "object" || rec.v !== ver || !rec.d || typeof rec.d !== "object") return false;
      if (ttl && Date.now() - (rec.t || 0) > ttl) { info.expired = true; return false; }
      for (const k of Object.keys(defaults)) if (hasOwn(rec.d, k) && sameType(defaults[k], rec.d[k])) raw[k] = rec.d[k];
      info.savedAt = rec.t || 0; return true;
    };
    const save = () => { if (!st) return; try { const t = Date.now(); st.setItem(key, JSON.stringify({v: ver, t, d: raw})); info.savedAt = t; info.error = null; }
      catch (e) { info.error = String((e && e.name) || e); console.warn("[indsin] تعذّر حفظ " + name + ":", e); } };
    const rec0 = read();
    if (rec0) { info.restored = apply(rec0); if (!info.restored && st) { try { st.removeItem(key); } catch (e) {} } }   // إصدار/صلاحية قديمة ⇒ تُحذف
    let q = false;
    const changed = () => { kick(); if (!q) { q = true; queueMicrotask(() => { q = false; save(); }); } };   // كتابات متتالية ⇒ حفظ واحد
    const methods = {
      reset: k => { if (k === undefined) { for (const f of Object.keys(defaults)) raw[f] = clone(defaults[f]); } else if (hasOwn(defaults, k)) raw[k] = clone(defaults[k]); changed(); },
      clear: () => { for (const f of Object.keys(defaults)) raw[f] = clone(defaults[f]); if (st) { try { st.removeItem(key); } catch (e) {} } info.restored = false; kick(); },
      save, has: k => hasOwn(raw, k), info: () => clone(info), keys: () => Object.keys(raw)
    };
    const obj = makeContainer(name, raw, methods, changed);
    if (st && area === "localStorage" && cfg.sync !== false) window.addEventListener("storage", e => {
      if (e.storageArea !== st || (e.key !== key && e.key !== null)) return;
      let rec = null; try { rec = e.newValue ? JSON.parse(e.newValue) : null; } catch (x) {}
      if (!(rec && apply(rec))) for (const f of Object.keys(defaults)) raw[f] = clone(defaults[f]);   // التبويب الآخر مسح البيانات ⇒ نعود للافتراضي
      kick();
    });
    return obj;
  }

  // ---------------------------------------------------------------- container.api
  //   الحقول التفاعلية: data · status · error · updated · loading (+ أي let إضافي)
  //   الإعداد: baseUrl · path (يُجلب تلقائياً) · method · headers · token · query · timeout · retry · backoff · cache · every (دوري)
  //            debounce · autoload · persist (آخر data تبقى في localStorage فتظهر فوراً قبل وصول الجديد) · pauseHidden · pick ("a.b") · body
  //   الدوال: get/post/put/patch/delete(path, …, opts) · request · refresh · abort · start · stop · reset · info
  function api(name, fields, cfg) {
    cfg = Object.assign({}, cfg);
    const raw = Object.assign({data: null, status: 0, error: null, updated: 0, loading: false}, clone(fields));
    const defaults = clone(raw), pkey = "rin:api:" + name, st = cfg.persist ? webStore("localStorage") : null;
    if (st) { try { const r = JSON.parse(st.getItem(pkey) || "null"); if (r && typeof r === "object" && hasOwn(r, "data")) { raw.data = r.data; raw.updated = r.updated || 0; } } catch (e) {} }
    const memo = new Map(), stats = {calls: 0, failed: 0, cached: 0, aborted: 0};
    let getCtl = null, seq = 0, lastReq = null, debT = 0, debRes = null, pollT = 0, polling = false, lastRun = 0;
    const sleep = ms => new Promise(r => setTimeout(r, ms));
    const pickPath = (j, p) => { if (!p) return j; for (const k of String(p).split(".")) { if (j == null) return undefined; j = j[k]; } return j; };

    // يضع نتيجة ناجحة في data: replace (الافتراضي) · append/prepend يدمجان المصفوفة الواردة مع الحالية (تحميل تدريجي/بث)
    //   dedupe="id": لا تتكرر العناصر ذات نفس قيمة الحقل · maxItems=N: يُقصّ الناتج إلى N عنصراً (append يُبقي الأحدث، prepend يُبقي الأول)
    function applyData(val, mode, o) {
      o = o || {};
      if (mode !== "replace") {
        const cur = Array.isArray(raw.data) ? raw.data : [], inc = Array.isArray(val) ? val : (val == null ? [] : [val]), idk = o.dedupe || cfg.dedupe;
        const fresh = idk ? inc.filter(x => !cur.some(y => y && x && y[idk] === x[idk])) : inc;
        let merged = mode === "prepend" ? fresh.concat(cur) : cur.concat(fresh);
        const mx = Number(o.maxItems != null ? o.maxItems : cfg.maxItems) || 0;
        if (mx > 0 && merged.length > mx) merged = mode === "prepend" ? merged.slice(0, mx) : merged.slice(merged.length - mx);
        val = merged;
      }
      raw.data = val; raw.error = null; raw.updated = Date.now();
      if (st) { try { st.setItem(pkey, JSON.stringify({data: raw.data, updated: raw.updated})); } catch (x) {} }
    }

    function buildUrl(path, o) {
      let p = String(path == null ? (cfg.path == null ? "" : cfg.path) : path);
      const params = o.params || {};
      p = p.replace(/:([A-Za-z_]\w*)/g, (m, k) => { if (!hasOwn(params, k)) throw new Error("المعامل :" + k + " غير مملوء في params"); return encodeURIComponent(params[k]); });
      const base = cfg.baseUrl == null ? "" : String(cfg.baseUrl).replace(/\/+$/, "");
      const full = /^https?:\/\//i.test(p) ? p : (base ? base + "/" + p.replace(/^\/+/, "") : p);
      const u = new URL(full, location.href);
      if (u.protocol !== "http:" && u.protocol !== "https:") throw new Error("يُسمح بروابط http/https فقط");
      const q = Object.assign({}, cfg.query, o.query);
      for (const k of Object.keys(q)) { const v = q[k]; if (v == null) continue; if (Array.isArray(v)) v.forEach(x => u.searchParams.append(k, String(x))); else u.searchParams.set(k, String(v)); }
      return u.href;
    }

    async function run(method, path, body, o) {
      o = o || {}; method = String(method || "GET").toUpperCase();
      const latest = o.latest !== undefined ? !!o.latest : method === "GET", mySeq = latest ? ++seq : seq;
      const cb = typeof o.then === "function" ? o.then : (typeof cfg.then === "function" ? cfg.then : null);
      stats.calls++; lastRun = Date.now();
      let u; try { u = buildUrl(path, o); } catch (e) { return finish(null, String(e.message || e), null, null, 0); }
      const ttlC = method === "GET" ? dur(o.cache != null ? o.cache : cfg.cache) : 0, hit = ttlC ? memo.get(u) : null;
      if (hit && Date.now() - hit.t < ttlC) { stats.cached++; return finish(hit.r, null, hit.json, hit.text, hit.r.status, true); }
      if (latest && getCtl) getCtl.abort();
      raw.loading = true; kick();
      const headers = Object.assign({Accept: "application/json"}, cfg.headers, o.headers);
      const tok = o.token != null ? o.token : cfg.token;
      if (tok && !Object.keys(headers).some(h => h.toLowerCase() === "authorization")) headers.Authorization = "Bearer " + tok;
      let payload; const b = body !== undefined ? body : (method === "GET" || method === "DELETE" ? undefined : cfg.body);
      if (b !== undefined && b !== null) {
        if (typeof b === "string" || (typeof FormData !== "undefined" && b instanceof FormData)) payload = b;
        else { payload = JSON.stringify(b); if (!Object.keys(headers).some(h => h.toLowerCase() === "content-type")) headers["Content-Type"] = "application/json"; }
      }
      const tries = 1 + Math.max(0, Math.trunc(Number(o.retry != null ? o.retry : cfg.retry) || 0)), back = dur(o.backoff != null ? o.backoff : cfg.backoff) || 500;
      const tmo = dur(o.timeout != null ? o.timeout : cfg.timeout) || 15000;
      let res = null, text = "", err = null;
      for (let attempt = 1; ; attempt++) {
        const c = new AbortController(); let timedOut = false; if (latest) getCtl = c;
        const tm = setTimeout(() => { timedOut = true; c.abort(); }, tmo);
        res = null; err = null;
        try { res = await fetch(u, {method, headers, body: payload, signal: c.signal, credentials: cfg.credentials || "same-origin"}); text = await res.text(); }
        catch (e) { err = timedOut ? "timeout" : String((e && e.message) || e); if (!timedOut && (c.signal.aborted || (latest && mySeq !== seq))) { stats.aborted++; return {ok: false, aborted: true}; } }
        clearTimeout(tm);
        if (latest && mySeq !== seq) { stats.aborted++; return {ok: false, aborted: true}; }   // وصل ردّ قديم بعد طلب أحدث: يُتجاهل
        const retryable = err || (res && (res.status >= 500 || res.status === 429 || res.status === 408));
        if (retryable && attempt < tries) { await sleep(back * Math.pow(2, attempt - 1)); if (latest && mySeq !== seq) { stats.aborted++; return {ok: false, aborted: true}; } continue; }
        break;
      }
      let json = null;
      if (res && text) { const ct = res.headers.get("content-type") || ""; if (/json/i.test(ct) || /^\s*[\[{]/.test(text)) { try { json = JSON.parse(text); } catch (e) {} } }
      const r = res ? {ok: res.ok, status: res.status, statusText: res.statusText} : null;
      if (ttlC && r && r.ok) memo.set(u, {t: Date.now(), r, json, text});
      return finish(r, err, json, text, res ? res.status : 0, false);

      function finish(r, e, j, t, status, cached) {
        const ok = !!(r && r.ok) && !e;
        raw.loading = false; raw.status = status;
        if (ok) {
          const d = o.pick !== undefined || cfg.pick ? pickPath(j, o.pick !== undefined ? o.pick : cfg.pick) : j;
          const val = d !== undefined && d !== null ? d : (j !== null ? j : (t === "" ? null : t));
          const ap = o.append !== undefined ? o.append : cfg.append;
          applyData(val, ap === true || ap === "append" ? "append" : ap === "prepend" ? "prepend" : "replace", o);
        } else { stats.failed++; raw.error = e || ("HTTP " + status + (r && r.statusText ? ": " + r.statusText : "")); }   // آخر data ناجحة تبقى ظاهرة
        kick();
        const out = {ok, status, error: ok ? null : raw.error, json: j, body: t, cached: !!cached};
        if (cb) { try { cb(out); } catch (x) { console.error("[indsin] then:", x); } }
        return out;
      }
    }

    function call(method, path, body, o) {
      o = o || {}; lastReq = [method, path, body, o];
      const d = dur(o.debounce != null ? o.debounce : cfg.debounce);
      if (!d) return run(method, path, body, o);
      clearTimeout(debT); if (debRes) debRes({ok: false, aborted: true});
      return new Promise(res => { debRes = res; debT = setTimeout(() => { debRes = null; run(method, path, body, o).then(res); }, d); });
    }
    const refresh = () => lastReq ? run(lastReq[0], lastReq[1], lastReq[2], lastReq[3]) : run(cfg.method || "GET", cfg.path, undefined, {});

    function schedule() { clearTimeout(pollT); const ev = dur(cfg.every); if (polling && ev) pollT = setTimeout(tick, ev); }
    async function tick() {
      if (!polling) return;
      if ((document.hidden && cfg.pauseHidden !== false) || navigator.onLine === false) { schedule(); return; }   // التبويب مخفي/بلا اتصال: لا طلبات
      try { await refresh(); } catch (e) { console.error("[indsin] " + name + ":", e); }
      schedule();
    }
    const start = () => { if (polling || !dur(cfg.every)) return; polling = true; schedule(); };
    const stop = () => { polling = false; clearTimeout(pollT); };
    document.addEventListener("visibilitychange", () => { const ev = dur(cfg.every); if (polling && ev && !document.hidden && Date.now() - lastRun >= ev) { clearTimeout(pollT); tick(); } });
    window.addEventListener("online", () => { if (polling) { clearTimeout(pollT); tick(); } });

    // بث حيّ (Server-Sent Events): كل رسالة تُحدّث data فور وصولها بلا استطلاع. streamMode: replace (الافتراضي) | append | prepend
    //   يعيد EventSource الاتصال تلقائياً؛ وتظهر حالة الانقطاع في error ثم تُمحى عند أول رسالة جديدة.
    let es = null;
    function listen() {
      if (es || !cfg.stream) return;
      if (typeof EventSource === "undefined") { raw.error = "EventSource unsupported"; kick(); return; }
      let u; try { u = buildUrl(cfg.stream, {}); } catch (e) { raw.error = String((e && e.message) || e); kick(); return; }
      es = new EventSource(u, {withCredentials: cfg.credentials === "include"});
      es.onopen = () => { raw.status = 200; raw.error = null; kick(); };
      es.onmessage = ev => {
        let j; try { j = JSON.parse(ev.data); } catch (e) { j = ev.data; }
        const v = cfg.pick ? pickPath(j, cfg.pick) : j;
        if (v === undefined) return;
        raw.status = 200; applyData(v, cfg.streamMode === "append" ? "append" : cfg.streamMode === "prepend" ? "prepend" : "replace", {}); kick();
      };
      es.onerror = () => { raw.error = "stream disconnected"; kick(); };
    }
    const unlisten = () => { if (es) { es.close(); es = null; } };

    const methods = {
      more: (p, o) => call("GET", p, undefined, Object.assign({append: true, latest: false}, o)),   // تحميل صفحة إضافية تُلحَق بـ data
      listen, get: (p, o) => call("GET", p, undefined, o), delete: (p, o) => call("DELETE", p, undefined, o),
      post: (p, b, o) => call("POST", p, b, o), put: (p, b, o) => call("PUT", p, b, o), patch: (p, b, o) => call("PATCH", p, b, o),
      request: (m, p, b, o) => call(m, p, b, o), refresh,
      abort: () => { if (getCtl) getCtl.abort(); clearTimeout(debT); },
      start, stop: () => { stop(); unlisten(); }, reset: () => { for (const f of Object.keys(defaults)) raw[f] = clone(defaults[f]); kick(); },
      info: () => Object.assign({name, baseUrl: cfg.baseUrl, polling, every: dur(cfg.every), lastStatus: raw.status}, stats)
    };
    const obj = makeContainer(name, raw, methods, kick);
    if (cfg.stream && cfg.autoload !== false) setTimeout(listen, 0);
    if (cfg.autoload !== false && (cfg.path != null || dur(cfg.every))) setTimeout(() => { refresh(); start(); }, 0);
    else if (dur(cfg.every) && cfg.autoload === false) start();
    return obj;
  }
  // callApi(c, method, path, [body], [opts]) — نفس توقيع المفسّر الأصلي: GET/DELETE الرابع opts، وPOST/PUT/PATCH الرابع body والخامس opts
  const callApi = (c, method, path, a, b) => { if (typeof c === "string") c = CT[c]; if (!c) throw new Error("callApi: حاوية غير معرَّفة"); const m = String(method).toUpperCase(), w = m === "POST" || m === "PUT" || m === "PATCH"; return c.request(m, path, w ? a : undefined, w ? b : a); };
  const cget = (n, f) => { const c = CT[n]; return c ? c[f] : undefined; };
  const cset = (n, f, v) => { const c = CT[n]; if (c) c[f] = v; return v; };

  let B = [], epoch = 0;   // epoch++ ⇒ يُعاد تطبيق كل الخصائص (تغيّر الثيم/الحجم)؛ آخر قيمة مطبَّقة تُحفَظ على الربط نفسه
  const sortB = list => list.map((b, i) => [b, i]).sort((x, y) => { const rk = k => { const m = SFX.exec(k[0][1]); return m && !(k[0][1] in P) ? RANK[m[2]] : 0; }; return rk(x) - rk(y) || x[1] - y[1]; }).map(x => x[0]);
  function runList(L) {
    for (let i = 0; i < L.length; i++) {
      const b = L[i]; let v, key = b[1];
      if (key === "__each__") { runEach(b); continue; }
      if (!(key in P)) { const m = SFX.exec(key); if (m && m[1] in P) { if (!sfxMatch(m[2])) continue; key = m[1]; } }
      try { v = typeof b[2] === "function" ? b[2]() : b[2]; } catch (e) { console.error("[indsin] " + b[0] + "." + b[1] + ":", e); continue; }
      const sv = typeof v === "object" ? JSON.stringify(v) : v;
      if (b._e === epoch && b._v === sv) continue;
      b._e = epoch; b._v = sv;
      const el = $(b[0]); if (!el) continue;
      if (/^(bg|background|gradient)(_|$)/.test(b[1])) el.dataset.hasBg = "1";
      (P[key] || ((e, v2) => FALLBACK(e, key, v2)))(el, v);
    }
  }
  const run = () => runList(B);
  // <<each xs as p, i>> على بيانات حيّة: b[2] = [قائمة(), قالبHTML, (p,i)=>ربط[], (p,i)=>معالجات[]]. تُعاد بناء العناصر فقط عندما يتغيّر محتوى القائمة؛
  // وإلا يُعاد تقييم ربط كل عنصر وحده (فيُكتب في الـ DOM ما تغيّر فقط). ids القالب تُلحَق بـ ~k ليبقى كل عنصر فريداً.
  let SS = null;   // حالة الصفحة (warp) لمعالجات الربط داخل <<each>>
  // ربط ثنائي الاتجاه: __bind__ (warp: name,key) و__bindc__ (حقل حاوية: container,field,key)
  function attachBind(el, h) {
    if (h[1] === "__bind__") {
      const S = SS, name = h[2], key = h[3];
      if (el.classList.contains("in-rating") || el.classList.contains("in-pagination") || el.classList.contains("in-w")) { el.addEventListener("in-change", e => { S[name] = e.detail; }); return; }
      if (key === "checked") el.addEventListener("change", () => { S[name] = el.checked; });
      else el.addEventListener("input", () => { const cur = S[name]; S[name] = (typeof cur === "number" || el.type === "range" || el.type === "number") && el.value !== "" ? Number(el.value) : el.value; });
      return;
    }
    const o = CT[h[2]], f = h[3]; if (!o) return;
    if (h[4] === "checked") el.addEventListener("change", () => { o[f] = el.checked; });
    else el.addEventListener("input", () => { const cur = o[f]; o[f] = (typeof cur === "number" || el.type === "range" || el.type === "number") && el.value !== "" ? Number(el.value) : el.value; });
  }
  function runEach(b) {
    const d = b[2], el = $(b[0]); if (!el) return;
    let L; try { L = d[0](); } catch (e) { console.error("[indsin] each " + b[0] + ":", e); return; }
    const arr = (Array.isArray(L) ? L : typeof L === "number" ? Array.from({length: Math.max(0, Math.min(L | 0, 2000))}, (_, k) => k) : (L && typeof L === "object" ? Object.values(L) : [])).slice(0, 2000);
    const items = b._items || (b._items = []);
    // مطابقة بالموضع: عنصر لم يتغيّر محتواه يبقى بعقدته وربطه (تركيز الإدخال والتمرير يسلَمان)؛ المتغيّر وحده يُعاد بناؤه، والزائد يُحذف، والجديد يُضاف
    arr.forEach((it, k) => {
      const sig = JSON.stringify(it === undefined ? null : it);
      if (items[k] && items[k].sig === sig) return;
      const w = document.createElement("div"); w.style.display = "contents";
      w.innerHTML = d[1].replace(/ id="([^"]*)"/g, (m, id) => ' id="' + id + "~" + k + '"');
      const kids = d[2](it, k).map(x => [x[0] + "~" + k, x[1], x[2]]);
      d[3](it, k).forEach(h => { const e2 = w.querySelector("[id=\"" + h[0] + "~" + k + "\"]"); if (e2 && (h[1] === "__bind__" || h[1] === "__bindc__")) attachBind(e2, [h[0], h[1], h[2], h[3], h[4]]); else if (e2) e2.addEventListener(h[1], ev => { if (h[1] === "submit") ev.preventDefault(); try { h[2](ev); } catch (x) { console.error("[indsin] handler:", x); } }); });
      if (items[k]) el.replaceChild(w, items[k].el); else el.appendChild(w);
      items[k] = {sig, el: w, kids: sortB(kids)};
    });
    while (items.length > arr.length) el.removeChild(items.pop().el);
    runList(items.reduce((acc, x) => acc.concat(x.kids), []));
  }
  function boot(S, bindings, handlers) {
    SS = S;
    B = sortB(bindings);;
    try { const t = localStorage.getItem("in-theme"); if (t === "dark" || t === "light") document.documentElement.setAttribute("data-theme", t); } catch (e) {}
    document.querySelectorAll(".in-marquee").forEach(initMarquee); if (document.querySelector(".in-gallery")) lbInstall();
    document.querySelectorAll("details.in-dropdown").forEach(initDropdown);
    let rq = 0; const redo = () => { if (rq) return; rq = requestAnimationFrame(() => { rq = 0; epoch++; run(); }); };
    window.addEventListener("resize", redo); try { window.matchMedia("(prefers-color-scheme: dark)").addEventListener("change", redo); } catch (e) {}
    // الخلفية أولاً كي يعرف color الزر أنه نص لا تعبئة
    B.forEach(b => { if (/^(bg|background|gradient)(_|$)/.test(b[1])) { const e = $(b[0]); if (e) e.dataset.hasBg = "1"; } });
    handlers.forEach(attachHandler);
    run();
  }
  function attachHandler(h) {
    const el = $(h[0]); if (!el) return;
    if (h[1] === "__bind__" || h[1] === "__bindc__") { attachBind(el, h); return; }
    if (h[1] === "in-visible") observe(el); else if (h[1] === "in-swipel" || h[1] === "in-swiper") watchSwipe(el);
    el.addEventListener(h[1], ev => { if (h[1] === "submit") ev.preventDefault(); try { h[2](ev); } catch (e) { console.error("[indsin] handler:", e); } });
  }
  // ===== واجهة التوسعة (DOM لـ Rin): إضافة/حذف عناصر بعد boot دون إعادة بناء الصفحة =====
  // extend(bindings, handlers, root): يضيف ربطاً ومعالجات لعناصر أُدرجت للتوّ داخل root ويطبّقها فوراً.
  // retract(ids): يزيل ربط العناصر المحذوفة. refresh(): يعيد تطبيق كل الخصائص.
  function extend(bindings, handlers, root) {
    const nb = sortB(bindings);
    nb.forEach(b => { if (/^(bg|background)(_|$)/.test(b[1])) { const e = $(b[0]); if (e) e.dataset.hasBg = "1"; } });
    B = B.concat(nb);
    if (root && root.querySelectorAll) { root.querySelectorAll(".in-marquee").forEach(initMarquee); if (document.querySelector(".in-gallery")) lbInstall(); root.querySelectorAll("details.in-dropdown").forEach(initDropdown); }
    handlers.forEach(attachHandler);
    runList(nb);
  }
  function retract(ids) { const s = new Set(ids); B = B.filter(b => !s.has(b[0])); }
  function refresh() { epoch++; run(); }
  // ── مكتبات indsin (.inss/.inson بمصادر js/ts): Indsin.defineLibrary("acme", {functions:{…}}) — docs/indsin_libraries.md ──
  //   التعريفات المتعددة لنفس الاسم تُدمَج (اللاحق يغلب). تُستعمل كـ acme.fn(...) في تعابير indsin.
  const libs = Object.create(null);
  const readyHooks = [];
  function defineLibrary(name, def) {
    if (typeof name !== "string" || !name) throw new TypeError("defineLibrary: library name must be a non-empty string");
    const fns = def && typeof def.functions === "object" ? def.functions : def;
    const lib = libs[name] || (libs[name] = Object.create(null));
    for (const k of Object.keys(fns || {})) if (typeof fns[k] === "function") lib[k] = fns[k];
    if (def && typeof def.onReady === "function") readyHooks.push(def.onReady);
    return lib;
  }
  function libsReady() { while (readyHooks.length) { try { readyHooks.shift()(); } catch (e) { console.error("indsin library onReady:", e); } } }
  return {state, actions, natives, boot, extend, retract, refresh, P, indsin, theme, storage, api, callApi, cget, cset, containers: CT, libs, defineLibrary, libsReady};
})();
)JS";

// ---- جسر المحرّك الأصلي ↔ الويب: يرسم DrawList (JSON من rin_indsin_render_json) على <canvas> داخل الصفحة نفسها ----
const char* kHybridJs = R"JS(
(function () {
  const holder = document.getElementById("indsin-native"); if (!holder) return;
  let data; try { data = JSON.parse(holder.textContent); } catch (e) { console.error("[indsin] native json:", e); return; }
  const root = document.getElementById("indsin-root"), cv = document.createElement("canvas"), wrap = document.createElement("div");
  wrap.className = "in-native-wrap"; wrap.hidden = true; wrap.appendChild(cv);
  const W = Math.max(1, data.canvas.width), H = Math.max(1, data.canvas.height), dpr = window.devicePixelRatio || 1;
  cv.width = Math.round(W * dpr); cv.height = Math.round(H * dpr); cv.style.width = W + "px"; cv.style.height = H + "px"; cv.setAttribute("role", "img"); cv.setAttribute("aria-label", "Native Indsin engine render");
  const ctx = cv.getContext("2d"); ctx.scale(dpr, dpr);
  const rr = (x, y, w, h, r) => { r = Math.max(0, Math.min(r || 0, w / 2, h / 2)); ctx.beginPath(); if (r > 0 && ctx.roundRect) ctx.roundRect(x, y, w, h, r); else ctx.rect(x, y, w, h); };
  const wrapText = (t, w) => { const out = []; String(t).split("\n").forEach(par => { let line = ""; par.split(" ").forEach(wd => { const tr = line ? line + " " + wd : wd; if (line && ctx.measureText(tr).width > w) { out.push(line); line = wd; } else line = tr; }); out.push(line); }); return out; };
  ctx.fillStyle = data.canvas.background || "#fff"; ctx.fillRect(0, 0, W, H);
  (data.paint || []).forEach(p => {
    ctx.save(); ctx.globalAlpha = p.alpha == null ? 1 : p.alpha; ctx.fillStyle = ctx.strokeStyle = p.color || "#000";
    if (p.op === "fill_rect" || p.op === "scrim_rect") { rr(p.x, p.y, p.w, p.h, p.radius); ctx.fill(); }
    else if (p.op === "stroke_rect") { ctx.lineWidth = p.strokeWidth || 1; rr(p.x + ctx.lineWidth / 2, p.y + ctx.lineWidth / 2, p.w - ctx.lineWidth, p.h - ctx.lineWidth, p.radius); ctx.stroke(); }
    else if (p.op === "stroke_arc") { const a = Math.PI / 180, cx = p.x + p.w / 2, cy = p.y + p.h / 2; ctx.lineWidth = p.strokeWidth || 1; ctx.lineCap = "butt"; ctx.beginPath();
      ctx.ellipse(cx, cy, Math.max(0, p.w / 2), Math.max(0, p.h / 2), 0, (p.start || 0) * a, ((p.start || 0) + (p.sweep == null ? 360 : p.sweep)) * a); ctx.stroke(); }
    else if (p.op === "text") { const fs = Math.max(6, p.fontSize || 14); ctx.font = (p.bold ? "700 " : "400 ") + fs + "px system-ui,-apple-system,Segoe UI,sans-serif";
      const al = p.align === 1 ? "center" : p.align === 2 ? "right" : "left"; ctx.textAlign = al; const tx = al === "center" ? p.x + p.w / 2 : al === "right" ? p.x + p.w : p.x;
      ctx.beginPath(); ctx.rect(p.x, p.y, p.w, Math.max(p.h, fs * 1.4)); ctx.clip();
      if (p.singleLine || p.h < fs * 1.9) { ctx.textBaseline = "middle"; ctx.fillText(String(p.text), tx, p.y + p.h / 2); }
      else { ctx.textBaseline = "top"; wrapText(p.text, p.w).forEach((l, i) => ctx.fillText(l, tx, p.y + i * fs * 1.3)); } }
    ctx.restore();
  });
  const btn = document.createElement("button"); btn.id = "in-hybrid-toggle"; btn.type = "button"; btn.className = "in-hybrid-btn";
  const modes = ["web", "native", "split"]; let mi = 0;
  const apply = () => { const m = modes[mi]; root.hidden = m === "native"; wrap.hidden = m === "web"; document.body.classList.toggle("in-split", m === "split"); document.body.dataset.inView = m; btn.textContent = "View: " + m; };
  btn.addEventListener("click", () => { mi = (mi + 1) % modes.length; apply(); });
  const st = document.createElement("style"); st.textContent = ".in-native-wrap{padding:8px;overflow:auto}.in-native-wrap canvas{display:block;border-radius:8px;box-shadow:0 0 0 1px rgba(128,128,128,.35)}body.in-split{display:flex;gap:16px;align-items:flex-start}body.in-split #indsin-root{flex:1 1 0;min-width:0}.in-hybrid-btn{position:fixed;left:12px;bottom:12px;z-index:2000;padding:6px 12px;border-radius:99px;border:1px solid rgba(128,128,128,.5);background:rgba(20,20,30,.85);color:#fff;font:12px system-ui;cursor:pointer}@media print{.in-hybrid-btn{display:none}}";
  document.head.appendChild(st); root.after(wrap); document.body.appendChild(btn); apply();
  window.indsinNative = { data, canvas: cv, mode: () => modes[mi] };
})();
)JS";
