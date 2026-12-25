"""Owned game strings for Market, in every supported locale. MIT, MadMike."""
from pathlib import Path
import json
LANGUAGES=('enUS','zhTW','deDE','esES','frFR','itIT','koKR','plPL','esMX','jaJP','ptBR','ruRU','zhCN')
DATA={
'':'Market|市場|Markt|Mercado|Marché|Mercato|시장|Rynek|Mercado|市場|Mercado|Рынок|市场',
'Buy':'Buy|購買|Kaufen|Comprar|Acheter|Compra|구매|Kup|Comprar|購入|Comprar|Купить|购买',
'Sell':'Sell|出售|Verkaufen|Vender|Vendre|Vendi|판매|Sprzedaj|Vender|売却|Vender|Продать|出售',
'MyListings':'My Listings|我的刊登|Meine Angebote|Mis anuncios|Mes annonces|Le mie offerte|내 판매 목록|Moje oferty|Mis anuncios|出品一覧|Meus anúncios|Мои объявления|我的挂单',
'Search':'Search items…|搜尋物品…|Gegenstände suchen…|Buscar objetos…|Rechercher un objet…|Cerca oggetti…|아이템 검색…|Szukaj przedmiotów…|Buscar objetos…|アイテム検索…|Buscar itens…|Поиск предметов…|搜索物品…',
'All':'All items|所有物品|Alle Gegenstände|Todos los objetos|Tous les objets|Tutti gli oggetti|모든 아이템|Wszystkie przedmioty|Todos los objetos|すべてのアイテム|Todos os itens|Все предметы|所有物品',
'Ask':'Asking price|要價|Verkaufspreis|Precio pedido|Prix demandé|Prezzo richiesto|판매 가격|Cena sprzedaży|Precio pedido|希望価格|Preço pedido|Запрашиваемая цена|要价',
'Payment':'Payment|付款|Bezahlung|Pago|Paiement|Pagamento|지불|Zapłata|Pago|支払い|Pagamento|Оплата|付款',
'Example':'2 Ist + 5 Perfect Amethyst|2 Ist + 5 Perfect Amethyst|2 Ist + 5 Perfect Amethyst|2 Ist + 5 Perfect Amethyst|2 Ist + 5 Perfect Amethyst|2 Ist + 5 Perfect Amethyst|2 Ist + 5 Perfect Amethyst|2 Ist + 5 Perfect Amethyst|2 Ist + 5 Perfect Amethyst|2 Ist + 5 Perfect Amethyst|2 Ist + 5 Perfect Amethyst|2 Ist + 5 Perfect Amethyst|2 Ist + 5 Perfect Amethyst',
'Loading':'Loading offers…|載入刊登中…|Angebote werden geladen…|Cargando ofertas…|Chargement des offres…|Caricamento offerte…|거래 목록 불러오는 중…|Wczytywanie ofert…|Cargando ofertas…|出品を読み込み中…|Carregando ofertas…|Загрузка предложений…|正在载入挂单…',
'Hint':'Offers persist between games. Hover an item to inspect its stats.|刊登會跨遊戲保留。游標停在物品上可查看屬性。|Angebote bleiben zwischen Spielen erhalten. Gegenstand für Werte berühren.|Las ofertas se conservan entre partidas. Pasa el cursor para ver atributos.|Les offres persistent entre les parties. Survolez un objet pour voir ses attributs.|Le offerte restano tra le partite. Passa sullo oggetto per vederne le statistiche.|거래 목록은 게임 간에 유지됩니다. 아이템에 마우스를 올리면 능력치를 볼 수 있습니다.|Oferty pozostają między grami. Najedź na przedmiot, aby zobaczyć statystyki.|Las ofertas se conservan entre partidas. Pasa el cursor para ver atributos.|出品はゲームをまたいで保持されます。アイテムにカーソルを合わせると性能を確認できます。|As ofertas persistem entre partidas. Passe o cursor no item para ver os atributos.|Предложения сохраняются между играми. Наведите курсор для просмотра свойств.|挂单会跨游戏保留。悬停于物品上可查看属性。',
'Page':'Page|頁|Seite|Página|Page|Pagina|페이지|Strona|Página|ページ|Página|Страница|页',
'List':'List Item|刊登物品|Anbieten|Publicar objeto|Mettre en vente|Metti in vendita|판매 등록|Wystaw przedmiot|Publicar objeto|出品|Anunciar item|Выставить|挂售物品',
'Collect':'Collect Payment|領取付款|Zahlung abholen|Cobrar pago|Récupérer le paiement|Riscuoti pagamento|대금 수령|Odbierz zapłatę|Cobrar pago|代金を受け取る|Receber pagamento|Получить оплату|领取付款',
'Cancel':'Cancel / Return|取消並取回|Abbrechen / Zurück|Cancelar / Recuperar|Annuler / Récupérer|Annulla / Restituisci|취소 / 반환|Anuluj / Odbierz|Cancelar / Recuperar|取消・返却|Cancelar / Devolver|Отменить / Вернуть|取消并取回',
'Ready':'Select a listing to inspect or trade.|選擇刊登以查看或交易。|Angebot zum Prüfen oder Handeln wählen.|Selecciona una oferta para verla o comerciar.|Sélectionnez une annonce pour examiner ou échanger.|Seleziona un’offerta da esaminare o scambiare.|확인하거나 거래할 목록을 선택하세요.|Wybierz ofertę, aby ją obejrzeć lub dokonać wymiany.|Selecciona una oferta para verla o comerciar.|出品を選択して確認・取引します。|Selecione uma oferta para examinar ou negociar.|Выберите предложение для просмотра или обмена.|选择挂单以查看或交易。',
'Working':'Processing…|處理中…|Wird bearbeitet…|Procesando…|Traitement…|Elaborazione…|처리 중…|Przetwarzanie…|Procesando…|処理中…|Processando…|Обработка…|处理中…',
'Purchased':'Trade completed.|交易完成。|Handel abgeschlossen.|Intercambio completado.|Échange terminé.|Scambio completato.|거래 완료.|Wymiana zakończona.|Intercambio completado.|取引が完了しました。|Troca concluída.|Обмен завершён.|交易完成。',
'Listed':'Item listed. Waiting for a buyer.|物品已刊登，等待買家。|Gegenstand angeboten. Warte auf Käufer.|Objeto publicado. Esperando comprador.|Objet en vente. En attente d’un acheteur.|Oggetto in vendita. In attesa di un acquirente.|아이템 등록 완료. 구매자를 기다립니다.|Przedmiot wystawiony. Oczekiwanie na kupca.|Objeto publicado. Esperando comprador.|出品しました。購入者を待っています。|Item anunciado. Aguardando comprador.|Предмет выставлен. Ожидание покупателя.|物品已挂售，等待买家。',
'Collected':'Payment collected.|已領取付款。|Zahlung abgeholt.|Pago cobrado.|Paiement récupéré.|Pagamento riscosso.|대금 수령 완료.|Zapłata odebrana.|Pago cobrado.|代金を受け取りました。|Pagamento recebido.|Оплата получена.|已领取付款。',
'Returned':'Item returned.|物品已歸還。|Gegenstand zurückgegeben.|Objeto devuelto.|Objet rendu.|Oggetto restituito.|아이템 반환 완료.|Przedmiot zwrócony.|Objeto devuelto.|アイテムが返却されました。|Item devolvido.|Предмет возвращён.|物品已归还。',
'Failed':'Action failed. Check your payment and inventory space.|操作失敗。請確認付款與背包空間。|Aktion fehlgeschlagen. Zahlung und Inventarplatz prüfen.|La acción falló. Revisa el pago y el espacio del inventario.|Échec de l’action. Vérifiez le paiement et la place disponible.|Azione non riuscita. Controlla il pagamento e lo spazio.|실패했습니다. 지불할 아이템과 소지품 공간을 확인하세요.|Operacja nieudana. Sprawdź zapłatę i miejsce w ekwipunku.|La acción falló. Revisa el pago y el espacio del inventario.|失敗しました。支払いと所持品の空きを確認してください。|Ação falhou. Confira o pagamento e o espaço no inventário.|Не удалось выполнить действие. Проверьте оплату и место.|操作失败。请确认付款与背包空间。',
'Softcore':'Softcore|一般模式|Softcore|Normal|Normal|Normale|일반|Zwykły|Normal|通常|Normal|Обычный|普通模式',
'Hardcore':'Hardcore|專家模式|Hardcore|Incondicional|Extrême|Hardcore|하드코어|Zawodowiec|Extremo|ハードコア|Hardcore|Героический|专家模式',
'Normal':'Normal|普通|Normal|Normal|Normal|Normale|일반|Zwykły|Normal|ノーマル|Normal|Обычный|普通',
'Superior':'Superior|超強|Überlegen|Superior|Supérieur|Superiore|고급|Wyjątkowy|Superior|上質|Superior|Превосходный|超强',
'Magic':'Magic|魔法|Magisch|Mágico|Magique|Magico|마법|Magiczny|Mágico|マジック|Mágico|Магический|魔法',
'Set':'Set|套裝|Set|Conjunto|Ensemble|Set|세트|Zestaw|Conjunto|セット|Conjunto|Комплект|套装',
'Rare':'Rare|稀有|Selten|Raro|Rare|Raro|희귀|Rzadki|Raro|レア|Raro|Редкий|稀有',
'Unique':'Unique|獨特|Einzigartig|Único|Unique|Unico|고유|Unikatowy|Único|ユニーク|Único|Уникальный|独特',
'Crafted':'Crafted|手工藝|Gefertigt|Fabricado|Fabriqué|Creato|제작|Wytworzony|Fabricado|クラフト|Criado|Созданный|手工艺',
'Inferior':'Inferior|劣質|Minderwertig|Inferior|Inférieur|Inferiore|하급|Niskiej jakości|Inferior|粗悪|Inferior|Низкого качества|劣质',
'Ethereal':'Ethereal|無形|Ätherisch|Etéreo|Éthéré|Etereo|무형|Eteryczny|Etéreo|イシリアル|Etéreo|Бесплотный|无形',
'Sockets':'sockets|個鑲孔|Sockel|huecos|châsses|incavi|홈|gniazd|huecos|ソケット|engastes|гнёзд|个镶孔',
'available':'Available|可交易|Verfügbar|Disponible|Disponible|Disponibile|구매 가능|Dostępny|Disponible|購入可能|Disponível|Доступно|可交易',
'active':'Waiting for buyer|等待買家|Warte auf Käufer|Esperando comprador|En attente d’acheteur|In attesa di acquirente|구매자 대기|Oczekiwanie na kupca|Esperando comprador|購入者待ち|Aguardando comprador|Ожидание покупателя|等待买家',
'sold':'Sold — collect payment|已售出 — 領取付款|Verkauft — Zahlung abholen|Vendido — cobrar|Vendu — récupérer le paiement|Venduto — riscuoti|판매 완료 — 대금 수령|Sprzedano — odbierz zapłatę|Vendido — cobrar|売却済み・代金受取|Vendido — receber|Продано — получите оплату|已售出 — 领取付款',
'expired':'Unsold — return item|未售出 — 取回物品|Unverkauft — zurückholen|Sin vender — recuperar|Invendu — récupérer|Invenduto — riprendi|미판매 — 반환|Niesprzedany — odbierz|Sin vender — recuperar|未売却・返却|Não vendido — devolver|Не продано — верните предмет|未售出 — 取回物品',
'listing':'Preparing listing|準備刊登|Angebot wird vorbereitet|Preparando anuncio|Préparation de l’annonce|Preparazione offerta|등록 준비 중|Przygotowywanie oferty|Preparando anuncio|出品準備中|Preparando anúncio|Подготовка объявления|准备挂单',
'claiming':'Payment pending|付款待處理|Zahlung ausstehend|Pago pendiente|Paiement en attente|Pagamento in attesa|대금 처리 중|Zapłata oczekuje|Pago pendiente|代金処理待ち|Pagamento pendente|Оплата ожидается|付款待处理',
'Unavailable':'Unavailable|暫時無法交易|Nicht verfügbar|No disponible|Indisponible|Non disponibile|이용 불가|Niedostępny|No disponible|利用不可|Indisponível|Недоступно|暂时无法交易',
'Cursor':'Put the held item down first.|請先放下手中的物品。|Lege zuerst den gehaltenen Gegenstand ab.|Suelta primero el objeto del cursor.|Posez d’abord l’objet tenu.|Posa prima l’oggetto tenuto.|먼저 들고 있는 아이템을 내려놓으세요.|Najpierw odłóż trzymany przedmiot.|Suelta primero el objeto del cursor.|手に持ったアイテムを置いてください。|Solte primeiro o item segurado.|Сначала положите предмет с курсора.|请先放下手中的物品。',
'InvalidPrice':'Enter an asking price, for example 2 Ist. Use up to 3 currencies and 60 items.|請輸入要價，例如 2 Ist。最多 3 種貨幣、60 件物品。|Preis eingeben, z. B. 2 Ist. Höchstens 3 Währungen und 60 Gegenstände.|Introduce un precio, por ejemplo 2 Ist. Máximo 3 monedas y 60 objetos.|Saisissez un prix, par exemple 2 Ist. Maximum 3 monnaies et 60 objets.|Inserisci un prezzo, ad esempio 2 Ist. Massimo 3 valute e 60 oggetti.|판매 가격을 입력하세요. 예: 2 Ist. 화폐 종류 최대 3개, 아이템 최대 60개.|Podaj cenę, np. 2 Ist. Maksymalnie 3 waluty i 60 przedmiotów.|Ingresa un precio, por ejemplo 2 Ist. Máximo 3 monedas y 60 objetos.|希望価格を入力してください。例: 2 Ist。通貨は3種類、アイテムは60個まで。|Insira um preço, por exemplo 2 Ist. Máximo de 3 moedas e 60 itens.|Введите цену, например 2 Ist. Не более 3 валют и 60 предметов.|请输入要价，例如 2 Ist。最多 3 种货币、60 件物品。',
'Runeword':'Runeword|符文之語|Runenwort|Palabra rúnica|Mot runique|Parola runica|룬워드|Słowo runiczne|Palabra rúnica|ルーンワード|Palavra rúnica|Рунное слово|符文之语',
'Runes':'Runes|符文|Runen|Runas|Runes|Rune|룬|Runy|Runas|ルーン|Runas|Руны|符文',
'Miscellaneous':'Miscellaneous|雜項|Verschiedenes|Varios|Divers|Varie|기타|Różne|Varios|その他|Diversos|Разное|杂项',
'Perfect':'Perfect rolls|完美屬性|Perfekte Werte|Atributos perfectos|Attributs parfaits|Valori perfetti|최상급 능력치|Doskonałe statystyki|Atributos perfectos|可変値最大|Atributos perfeitos|Идеальные свойства|完美属性',
'CompletedUnavailable':'Runeword offers unavailable this game. Other offers remain available.|本場遊戲無法提供符文之語，其他物品仍可交易。|Runenwortangebote in diesem Spiel nicht verfügbar. Andere Angebote bleiben verfügbar.|Las palabras rúnicas no están disponibles en esta partida. Las demás ofertas siguen disponibles.|Mots runiques indisponibles dans cette partie. Les autres offres restent disponibles.|Parole runiche non disponibili in questa partita. Le altre offerte restano disponibili.|이번 게임에서는 룬워드 상품을 이용할 수 없습니다. 다른 상품은 이용할 수 있습니다.|Słowa runiczne niedostępne w tej grze. Pozostałe oferty są dostępne.|Las palabras rúnicas no están disponibles en esta partida. Las demás ofertas siguen disponibles.|このゲームではルーンワードを販売できません。他の商品は購入できます。|Palavras rúnicas indisponíveis nesta partida. As outras ofertas continuam disponíveis.|Рунные слова недоступны в этой игре. Остальные предложения доступны.|本场游戏无法提供符文之语，其他物品仍可交易。'
}
DATA['Unidentified']='Unidentified item|未辨識物品|Nicht identifizierter Gegenstand|Objeto sin identificar|Objet non identifié|Oggetto non identificato|미확인 아이템|Niezidentyfikowany przedmiot|Objeto sin identificar|未鑑定アイテム|Item não identificado|Неопознанный предмет|未辨识物品'
DATA['SaleNotification']='[Market] Sold: {item}. Collect payment in My Listings.|[市場] 已售出：{item}。請至「我的刊登」領取付款。|[Markt] Verkauft: {item}. Zahlung unter Meine Angebote abholen.|[Mercado] Vendido: {item}. Cobra en Mis anuncios.|[Marché] Vendu : {item}. Récupérez le paiement dans Mes annonces.|[Mercato] Venduto: {item}. Riscuoti in Le mie offerte.|[시장] 판매 완료: {item}. 내 판매 목록에서 대금을 수령하세요.|[Rynek] Sprzedano: {item}. Odbierz zapłatę w Moich ofertach.|[Mercado] Vendido: {item}. Cobra en Mis anuncios.|[マーケット] 売却済み：{item}。自分の出品から代金を受け取ってください。|[Mercado] Vendido: {item}. Receba o pagamento em Meus anúncios.|[Рынок] Продано: {item}. Получите оплату в разделе Мои объявления.|[市场] 已售出：{item}。请至「我的挂单」领取付款。'
DATA['RandomJewels']='Random Jewels|隨機珠寶|Zufällige Juwelen|Joyas aleatorias|Joyaux aléatoires|Gioielli casuali|무작위 주얼|Losowe klejnoty|Joyas aleatorias|ランダムジュエル|Joias aleatórias|Случайные самоцветы|随机珠宝'
from market_extra_strings import EXTRA
assert not DATA.keys() & EXTRA.keys()
DATA.update(EXTRA)

def rows(first_id=65010):
    result=[]
    for i,(suffix,text) in enumerate(DATA.items()):
        parts=text.split('|');assert len(parts)==13,suffix
        result.append({'id':first_id+i,'Key':'MadMikeMarket'+suffix,**dict(zip(LANGUAGES,parts))})
    return result
if __name__=='__main__':
    path=Path(__file__).resolve().parents[1]/'resources/market-strings.json';path.write_text(json.dumps(rows(),ensure_ascii=False,indent=2)+'\n',encoding='utf-8');print(len(DATA),'strings × 13 locales')
