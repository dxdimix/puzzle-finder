# パズルどこ？（puzzle-finder）
旧名：ピースの場所さがし、パズルみっけ。
ジグソーパズルのピースを撮影すると、完成図のどこに入るかを地図と向きで示すWebアプリ。完成図を撮れば、どのパズルでも使える。招待リンクで進行状況を共有できる。

- 動く場所: GitHub Pages（main ブランチの /docs）https://dxdimix.github.io/puzzle-finder/ 。照合はすべて端末のブラウザ内で行う
- 手元で動かす: `python3 -m http.server -d docs`
- データベース: Supabase プロジェクト「General」（fqhkptkgxumvijupaoyv）の puzzle_boards / puzzle_images / puzzle_pieces / puzzle_users / puzzle_sessions / puzzle_members
- ログ: アプリのエラーは画面のメッセージ欄に出る。通信の記録は Supabase 管理画面 → General → Logs
- 端末内の記録: IndexedDB `piece-finder`（items / puzzles）。圏外でも使え、つながると同期する

## 構成
- docs/index.html 画面・保存・同期 / core.js 前処理と候補の絞り込み / worker.js 並列計算 / engine.js 計算エンジン(base64) / sw.js 圏外用の保存 / config.js 接続情報（公開してよいもののみ）
- docs/ui/ ボタンの画像（持ち主が用意した素材）。配色はこの素材（深緑 #116c65・クリーム #fff8ed・ミント #e0f2eb）に合わせる
- docs/ui/logo.svg ロゴ（持ち主の画像からSVGに起こしたもの）。icon-*.png はその絵の部分
- src/match.c 照合 / segment.c 切り抜き / build.sh で engine.wasm と engine.js を作り直す（要 `pip install ziglang`）
- src/make_reference.py 箱の写真と拡大写真から高精度な完成図を作る（手動用）
- src/test_*.js 精度確認。テスト用の画像は著作物のため入れていない
- supabase/puzzle_finder_init.sql 表と関数の定義（適用済み） / puzzle_finder_accounts.sql アカウントと履歴

## 共有の仕組み
- 招待リンクの `#j-…` が合言葉。知っている人は全員が閲覧・更新できる。puzzle_boards にはハッシュだけを保存し、別の端末でも開けるよう puzzle_members には合言葉そのものを持つ
- 表への直接アクセスは禁止。puzzle_* 関数だけが窓口（puzzle_me / puzzle_session は内部用で外から呼べない）。Supabaseの診断で出る「anon が SECURITY DEFINER 関数を実行できる」という警告は、この設計によるもの
- 変更は5秒ごとに同期。共有全体の削除は、作った人のアカウントだけができる
- 新規の共有は全体で1日100件まで

## アカウント
- 名前（12文字まで・重複不可）と4桁の番号。番号は bcrypt でハッシュ化。5回続けて間違えると10分、10回で1時間、20回で24時間ログインできない
- パズルは作った時点で自動的にサーバーへ保存する。端末内の IndexedDB は控え。アカウント導入前に端末内だけにあった記録は、ログインしたときに引き継ぐ
- 番号を忘れた人は、Supabase の SQL で `update puzzle_users set pin_hash = extensions.crypt('新しい番号', extensions.gen_salt('bf', 8)), fails = 0, locked_until = null where name = '名前'` を実行する

## 注意
- リポジトリは公開。完成図・ピースの写真・招待リンク・service_role 鍵を入れない
- 更新時は sw.js の `puzzle-v7` の番号を上げる
