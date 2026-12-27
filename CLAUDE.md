# パズルどこ？（puzzle-finder）
旧名：ピースの場所さがし、パズルみっけ。
ジグソーパズルのピースを撮影すると、完成図のどこに入るかを地図と向きで示すWebアプリ。完成図を撮れば、どのパズルでも使える。招待リンクで進行状況を共有できる。

- 動く場所: GitHub Pages（main ブランチの /docs）https://dxdimix.github.io/puzzle-finder/ 。照合はすべて端末のブラウザ内で行う
- 手元で動かす: `python3 -m http.server -d docs`
- データベース: Supabase プロジェクト「General」（fqhkptkgxumvijupaoyv）の puzzle_boards / puzzle_images / puzzle_pieces
- ログ: アプリのエラーは画面のメッセージ欄に出る。通信の記録は Supabase 管理画面 → General → Logs
- 端末内の記録: IndexedDB `piece-finder`（items / puzzles）。圏外でも使え、つながると同期する

## 構成
- docs/index.html 画面・保存・同期 / core.js 前処理と候補の絞り込み / worker.js 並列計算 / engine.js 計算エンジン(base64) / sw.js 圏外用の保存 / config.js 接続情報（公開してよいもののみ）
- docs/ui/ ボタンの画像（持ち主が用意した素材）。配色はこの素材（深緑 #116c65・クリーム #fff8ed・ミント #e0f2eb）に合わせる
- docs/ui/logo.svg ロゴ（持ち主の画像からSVGに起こしたもの）。icon-*.png はその絵の部分
- src/match.c 照合 / segment.c 切り抜き / build.sh で engine.wasm と engine.js を作り直す（要 `pip install ziglang`）
- src/make_reference.py 箱の写真と拡大写真から高精度な完成図を作る（手動用）
- src/test_*.js 精度確認。テスト用の画像は著作物のため入れていない
- supabase/puzzle_finder_init.sql 表と関数の定義（適用済み）

## 共有の仕組み
- 招待リンクの `#j-…` が合言葉。知っている人は全員が閲覧・更新できる。DBには合言葉のハッシュだけを保存する
- 表への直接アクセスは禁止。puzzle_create / open / sync / delete の4関数だけが窓口。Supabaseの診断で出る「anon が SECURITY DEFINER 関数を実行できる」という警告は、この設計によるもの
- 変更は5秒ごとに同期。共有全体の削除は、共有を始めた端末だけができる
- 新規の共有は全体で1日100件まで

## 注意
- リポジトリは公開。完成図・ピースの写真・招待リンク・service_role 鍵を入れない
- 更新時は sw.js の `puzzle-v6` の番号を上げる
