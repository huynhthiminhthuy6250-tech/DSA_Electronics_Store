(() => {
  const $ = (id) => document.getElementById(id);

  let chart10kInstance = null;
  let chart100kInstance = null;
  let prefixDebounceTimer = null;
  let toastHideTimer = null;
  let currentProducts = [];
  let currentViewMode = 'grid'; // 'grid' | 'table'
  let activeProductView = { type: 'all' };
  let editingProduct = null;
  let deletingProduct = null;

  // --- Tien ich dinh dang ---
  function formatVnd(value) {
    return new Intl.NumberFormat('vi-VN').format(Number(value) || 0) + ' ₫';
  }

  function formatDisplayName(name) {
    return String(name || '').replace(/\s+#\d+$/, '');
  }

  function escapeHtml(str) {
    return String(str)
      .replace(/&/g, '&amp;')
      .replace(/</g, '&lt;')
      .replace(/>/g, '&gt;')
      .replace(/"/g, '&quot;')
      .replace(/'/g, '&#39;');
  }

  const VI_MESSAGE_MAP = {
    'Khoang gia khong hop le (yeu cau 0 < minPrice <= maxPrice).': 'Khoảng giá không hợp lệ (yêu cầu 0 < giá từ ≤ giá đến).',
    'Khong tim thay san pham voi SKU nay.': 'Không tìm thấy sản phẩm với mã SKU này.',
    'Du lieu san pham khong hop le (SKU, ten, gia > 0, ton kho >= 0).': 'Dữ liệu sản phẩm không hợp lệ (SKU, tên, giá > 0, tồn kho ≥ 0).',
    'Khong the them san pham (SKU da ton tai hoac du lieu loi).': 'Không thể thêm sản phẩm (mã SKU đã tồn tại hoặc dữ liệu lỗi).',
    'Da them san pham thanh cong.': 'Đã thêm sản phẩm thành công.',
    'Gia moi phai lon hon 0.': 'Giá mới phải lớn hơn 0.',
    'Khong tim thay SKU de cap nhat gia.': 'Không tìm thấy mã SKU để cập nhật giá.',
    'Da cap nhat gia san pham.': 'Đã cập nhật giá sản phẩm.',
    'Thieu gia tri thay doi ton kho (delta).': 'Thiếu giá trị thay đổi tồn kho (delta).',
    'Khong tim thay SKU hoac ton kho sau cap nhat bi am.': 'Không tìm thấy mã SKU hoặc tồn kho sau cập nhật bị âm.',
    'Da cap nhat ton kho.': 'Đã cập nhật tồn kho.',
    'Khong tim thay SKU de xoa.': 'Không tìm thấy mã SKU để xóa.',
    'Khong the xoa san pham vi dang co don hang PENDING tham chieu toi SKU nay.': 'Không thể xóa sản phẩm vì đang có đơn hàng đang chờ (PENDING) tham chiếu tới mã SKU này.',
    'Xoa san pham that bai.': 'Xóa sản phẩm thất bại.',
    'Da xoa san pham.': 'Đã xóa sản phẩm.',
    'Thong tin don hang khong hop le (ma don, SKU, so luong > 0, uu tien 1..3).': 'Thông tin đơn hàng không hợp lệ (mã đơn, SKU, số lượng > 0, ưu tiên 1–3).',
    'Ma don hang da ton tai.': 'Mã đơn hàng đã tồn tại.',
    'Tao don hang that bai.': 'Tạo đơn hàng thất bại.',
    'Da tao don hang moi.': 'Đã tạo đơn hàng mới.',
    'Khong con don hang PENDING nao trong hang doi.': 'Không còn đơn hàng đang chờ (PENDING) nào trong hàng đợi.',
    'Da xu ly don uu tien cao nhat.': 'Đã xử lý đơn ưu tiên cao nhất.',
    'Khong tim thay don hang.': 'Không tìm thấy đơn hàng.',
    'Da huy don hang.': 'Đã hủy đơn hàng.',
    'Muc uu tien phai nam trong khoang 1..3.': 'Mức ưu tiên phải nằm trong khoảng 1–3.',
    'Da cap nhat muc uu tien don hang.': 'Đã cập nhật mức ưu tiên đơn hàng.',
    'Khong co thao tac kho nao de hoan tac.': 'Không có thao tác kho nào để hoàn tác.',
    'Khong co thao tac nao de hoan tac.': 'Không có thao tác nào để hoàn tác.',
    'Khong the hoan tac them san pham vi da phat sinh don hang PENDING.': 'Không thể hoàn tác thêm sản phẩm vì đã phát sinh đơn hàng đang chờ (PENDING).',
    'Khong tim thay san pham de hoan tac ton kho.': 'Không tìm thấy sản phẩm để hoàn tác tồn kho.',
    'Luu file CSV that bai.': 'Lưu file CSV thất bại.',
    'Da luu kho hang va don hang ra file CSV.': 'Đã lưu kho hàng và đơn hàng ra file CSV.',
    'Khong tim thay file benchmark_results.json.': 'Không tìm thấy file benchmark_results.json.',
  };

  const VI_MESSAGE_PATTERNS = [
    [/^Khong du ton kho \(ton kho hien tai:\s*(-?\d+),\s*yeu cau:\s*(-?\d+)\)\.?$/, (_, stock, qty) => `Không đủ tồn kho (tồn kho hiện tại: ${stock}, yêu cầu: ${qty}).`],
    [/^Don hang da duoc xu ly hoac da huy \(([^)]+)\)\.?$/, (_, status) => {
      const statusVi = status === 'PROCESSED' ? 'Đã xử lý' : (status === 'CANCELLED' ? 'Đã hủy' : status);
      return `Đơn hàng đã được xử lý hoặc đã hủy (${statusVi}).`;
    }],
    [/^Da hoan tac: Xoa san pham vua them \((.+)\)\.?$/, (_, sku) => `Đã hoàn tác: Xóa sản phẩm vừa thêm (${sku}).`],
    [/^Khong the hoan tac gia cho san pham \((.+)\)\.?$/, (_, sku) => `Không thể hoàn tác giá cho sản phẩm (${sku}).`],
    [/^Da hoan tac: Khoi phuc gia cu cho (.+)\.?$/, (_, sku) => `Đã hoàn tác: Khôi phục giá cũ cho ${sku.replace(/\.$/, '')}.`],
    [/^Khong the hoan tac ton kho cho (.+)\.?$/, (_, sku) => `Không thể hoàn tác tồn kho cho ${sku.replace(/\.$/, '')}.`],
    [/^Da hoan tac: Khoi phuc ton kho cu cho (.+)\.?$/, (_, sku) => `Đã hoàn tác: Khôi phục tồn kho cũ cho ${sku.replace(/\.$/, '')}.`],
    [/^Khong the hoan tac xoa san pham \((.+)\)\.?$/, (_, sku) => `Không thể hoàn tác xóa sản phẩm (${sku}).`],
    [/^Da hoan tac: Khoi phuc san pham da xoa \((.+)\)\.?$/, (_, sku) => `Đã hoàn tác: Khôi phục sản phẩm đã xóa (${sku}).`],
    [/^Them san pham (.+) \(stub\)$/, (_, sku) => `Đã thêm sản phẩm ${sku} (stub)`],
    [/^Doi gia (.+) \(stub\)$/, (_, sku) => `Đã đổi giá ${sku} (stub)`],
    [/^Doi ton kho (.+) \(stub\)$/, (_, sku) => `Đã đổi tồn kho ${sku} (stub)`],
    [/^Xoa san pham (.+) \(stub\)$/, (_, sku) => `Đã xóa sản phẩm ${sku} (stub)`],
  ];

  function formatVietnameseMessage(rawMsg) {
    const text = String(rawMsg ?? '').trim();
    if (!text) return '';
    if (Object.prototype.hasOwnProperty.call(VI_MESSAGE_MAP, text)) {
      return VI_MESSAGE_MAP[text];
    }
    for (const [regex, formatter] of VI_MESSAGE_PATTERNS) {
      const match = text.match(regex);
      if (match) return formatter(...match);
    }
    return text;
  }

  function showToast(message, type = 'info') {
    const banner = $('toastBanner');
    banner.textContent = formatVietnameseMessage(message);
    banner.className = 'toast';
    if (type === 'error') banner.classList.add('toast-error');
    else if (type === 'success') banner.classList.add('toast-success');

    if (toastHideTimer) clearTimeout(toastHideTimer);
    toastHideTimer = setTimeout(() => {
      banner.classList.add('hidden');
      toastHideTimer = null;
    }, type === 'error' ? 6000 : 4500);
  }

  // --- SVG minh hoa anh xa truc tiep va duy nhat theo product.category ---
  const CATEGORY_ARTWORK = {
    GPU: {
      cls: 'art-gpu',
      svg: `
        <svg viewBox="0 0 120 80" fill="none" xmlns="http://www.w3.org/2000/svg" aria-hidden="true">
          <rect x="8" y="14" width="6" height="50" rx="2" fill="#0F172A" stroke="currentColor" stroke-width="1.6"/>
          <path d="M5 14h6" stroke="currentColor" stroke-width="2" stroke-linecap="round"/>
          <rect x="14" y="17" width="96" height="44" rx="6" fill="#0F172A" fill-opacity="0.92" stroke="currentColor" stroke-width="2"/>
          <rect x="26" y="19" width="72" height="3.2" rx="1.6" fill="#22D3EE"/>
          <circle cx="43" cy="40" r="15" fill="#1E293B" stroke="#38BDF8" stroke-width="2"/>
          <circle cx="43" cy="40" r="4.5" fill="#0EA5E9"/>
          <path d="M43 26.5C47 30 47.5 34 45 36.2M56.5 40C53 44 49 44.5 46.8 42M43 53.5C39 50 38.5 46 41 43.8M29.5 40C33 36 37 35.5 39.2 38" stroke="#7DD3FC" stroke-width="2" stroke-linecap="round"/>
          <circle cx="81" cy="40" r="15" fill="#1E293B" stroke="#38BDF8" stroke-width="2"/>
          <circle cx="81" cy="40" r="4.5" fill="#0EA5E9"/>
          <path d="M81 26.5C85 30 85.5 34 83 36.2M94.5 40C91 44 87 44.5 84.8 42M81 53.5C77 50 76.5 46 79 43.8M67.5 40C71 36 75 35.5 77.2 38" stroke="#7DD3FC" stroke-width="2" stroke-linecap="round"/>
          <rect x="28" y="61" width="12" height="5" rx="1" fill="#F59E0B"/>
          <rect x="44" y="61" width="38" height="5" rx="1" fill="#F59E0B"/>
          <path d="M32 61v5M36 61v5M50 61v5M56 61v5M62 61v5M68 61v5M74 61v5" stroke="#92400E" stroke-width="1"/>
        </svg>`,
    },
    CPU: {
      cls: 'art-cpu',
      svg: `
        <svg viewBox="0 0 120 80" fill="none" xmlns="http://www.w3.org/2000/svg" aria-hidden="true">
          <g stroke="#FBBF24" stroke-width="2.4" stroke-linecap="round">
            <path d="M40 9v7M46.5 9v7M53 9v7M60 9v7M67 9v7M73.5 9v7M80 9v7"/>
            <path d="M40 64v7M46.5 64v7M53 64v7M60 64v7M67 64v7M73.5 64v7M80 64v7"/>
            <path d="M29 22h7M29 28.5h7M29 35h7M29 45h7M29 51.5h7M29 58h7"/>
            <path d="M84 22h7M84 28.5h7M84 35h7M84 45h7M84 51.5h7M84 58h7"/>
          </g>
          <rect x="36" y="16" width="48" height="48" rx="6" fill="#1E1B4B" stroke="currentColor" stroke-width="2"/>
          <rect x="43" y="23" width="34" height="34" rx="4" fill="#312E81" stroke="#A78BFA" stroke-width="1.6"/>
          <rect x="50" y="30" width="20" height="20" rx="2.5" fill="#6366F1" stroke="#DDD6FE" stroke-width="1.4"/>
          <path d="M55 36h10M55 40h6M55 44h10" stroke="#EEF2FF" stroke-width="1.5" stroke-linecap="round"/>
          <polygon points="40,59 45,59 40,54" fill="#FBBF24"/>
        </svg>`,
    },
    RAM: {
      cls: 'art-ram',
      svg: `
        <svg viewBox="0 0 120 80" fill="none" xmlns="http://www.w3.org/2000/svg" aria-hidden="true">
          <rect x="10" y="20" width="100" height="7" rx="3" fill="#0F172A"/>
          <rect x="12" y="21.5" width="19.2" height="4" rx="1.5" fill="#F43F5E"/>
          <rect x="31.2" y="21.5" width="19.2" height="4" fill="#F59E0B"/>
          <rect x="50.4" y="21.5" width="19.2" height="4" fill="#10B981"/>
          <rect x="69.6" y="21.5" width="19.2" height="4" fill="#06B6D4"/>
          <rect x="88.8" y="21.5" width="19.2" height="4" rx="1.5" fill="#A855F7"/>
          <path d="M10 27h100v26a3 3 0 0 1-3 3H13a3 3 0 0 1-3-3V27Z" fill="#064E3B" stroke="currentColor" stroke-width="2"/>
          <rect x="18" y="34" width="14" height="14" rx="2" fill="#0F172A" stroke="#34D399" stroke-width="1.2"/>
          <rect x="38" y="34" width="14" height="14" rx="2" fill="#0F172A" stroke="#34D399" stroke-width="1.2"/>
          <rect x="68" y="34" width="14" height="14" rx="2" fill="#0F172A" stroke="#34D399" stroke-width="1.2"/>
          <rect x="88" y="34" width="14" height="14" rx="2" fill="#0F172A" stroke="#34D399" stroke-width="1.2"/>
          <path d="M56 32l4 9-4 9M64 32l-4 9 4 9" stroke="#6EE7B7" stroke-width="1.5" stroke-linecap="round"/>
          <rect x="14" y="56" width="42" height="5.5" rx="1" fill="#FBBF24"/>
          <rect x="62" y="56" width="44" height="5.5" rx="1" fill="#FBBF24"/>
          <path d="M20 56v5.5M26 56v5.5M32 56v5.5M38 56v5.5M44 56v5.5M50 56v5.5M68 56v5.5M74 56v5.5M80 56v5.5M86 56v5.5M92 56v5.5M98 56v5.5" stroke="#92400E" stroke-width="1"/>
        </svg>`,
    },
    STORAGE: {
      cls: 'art-storage',
      svg: `
        <svg viewBox="0 0 120 80" fill="none" xmlns="http://www.w3.org/2000/svg" aria-hidden="true">
          <rect x="10" y="29" width="9" height="9" rx="1" fill="#FBBF24"/>
          <rect x="10" y="42" width="9" height="9" rx="1" fill="#FBBF24"/>
          <path d="M10 32h9M10 35h9M10 45h9M10 48h9" stroke="#92400E" stroke-width="1"/>
          <path d="M19 24h84a5 5 0 0 1 5 5v6.5a4.5 4.5 0 0 0 0 9V51a5 5 0 0 1-5 5H19V24Z" fill="#1C1917" stroke="currentColor" stroke-width="2"/>
          <rect x="26" y="31" width="14" height="18" rx="2" fill="#292524" stroke="#FBBF24" stroke-width="1.5"/>
          <circle cx="33" cy="40" r="3" fill="#F59E0B"/>
          <rect x="46" y="29" width="22" height="22" rx="2.5" fill="#292524" stroke="#FB923C" stroke-width="1.6"/>
          <rect x="74" y="29" width="22" height="22" rx="2.5" fill="#292524" stroke="#FB923C" stroke-width="1.6"/>
          <path d="M51 36h12M51 41h8M79 36h12M79 41h12" stroke="#FDE68A" stroke-width="1.4" stroke-linecap="round"/>
          <rect x="46" y="53" width="50" height="2.2" rx="1" fill="#F97316"/>
        </svg>`,
    },
    PERIPHERAL: {
      cls: 'art-peripheral',
      svg: `
        <svg viewBox="0 0 120 80" fill="none" xmlns="http://www.w3.org/2000/svg" aria-hidden="true">
          <rect x="9" y="24" width="66" height="34" rx="5" fill="#1F1221" stroke="currentColor" stroke-width="2"/>
          <g fill="#FB7185" fill-opacity="0.88">
            <rect x="15" y="30" width="7" height="6" rx="1.2"/>
            <rect x="24" y="30" width="7" height="6" rx="1.2"/>
            <rect x="33" y="30" width="7" height="6" rx="1.2"/>
            <rect x="42" y="30" width="7" height="6" rx="1.2"/>
            <rect x="51" y="30" width="7" height="6" rx="1.2"/>
            <rect x="60" y="30" width="9" height="6" rx="1.2"/>
            <rect x="15" y="38.5" width="10" height="6" rx="1.2"/>
            <rect x="27" y="38.5" width="7" height="6" rx="1.2"/>
            <rect x="36" y="38.5" width="7" height="6" rx="1.2"/>
            <rect x="45" y="38.5" width="7" height="6" rx="1.2"/>
            <rect x="54" y="38.5" width="15" height="6" rx="1.2"/>
            <rect x="15" y="47" width="11" height="5.5" rx="1.2"/>
            <rect x="28" y="47" width="28" height="5.5" rx="1.2" fill="#FB923C"/>
            <rect x="58" y="47" width="11" height="5.5" rx="1.2"/>
          </g>
          <rect x="85" y="21" width="25" height="39" rx="12.5" fill="#1F1221" stroke="currentColor" stroke-width="2"/>
          <path d="M97.5 21v14" stroke="#FDA4AF" stroke-width="1.5"/>
          <rect x="95.2" y="26.5" width="4.6" height="8" rx="2.3" fill="#FB923C"/>
          <path d="M91 49c2 3 11 3 13 0" stroke="#F43F5E" stroke-width="1.8" stroke-linecap="round"/>
        </svg>`,
    },
    OTHER: {
      cls: 'art-other',
      svg: `
        <svg viewBox="0 0 120 80" fill="none" xmlns="http://www.w3.org/2000/svg" aria-hidden="true">
          <path d="M60 14L90 29v24L60 68 30 53V29l30-15Z" fill="#1E293B" stroke="currentColor" stroke-width="2" stroke-linejoin="round"/>
          <path d="M30 29l30 15 30-15M60 44v24" stroke="#94A3B8" stroke-width="1.8" stroke-linejoin="round"/>
          <path d="M45 21.5l30 15" stroke="#CBD5E1" stroke-width="1.6" stroke-dasharray="3 3"/>
        </svg>`,
    },
  };

  function getProductArtwork(category) {
    const key = String(category || '').trim().toUpperCase();
    return CATEGORY_ARTWORK[key] || CATEGORY_ARTWORK.OTHER;
  }

  // --- DSA Inspector & API Fetch ---
  function updateInspector(meta) {
    if (!meta) return;
    $('metaFunction').textContent = meta.function || '—';
    $('metaStructure').textContent = meta.structure || '—';
    $('metaComplexity').textContent = meta.complexity || '—';
    $('metaElapsed').textContent =
      typeof meta.elapsed_ms === 'number' ? `${meta.elapsed_ms.toFixed(4)} ms` : '—';

    const modeBadge = $('metaEngineMode');
    const kpiEngine = $('kpiEngineStatus');
    if (meta.engine_mode === 'real_dsa') {
      modeBadge.textContent = 'DSA thật';
      modeBadge.className = 'badge badge-success';
      kpiEngine.textContent = 'DSA thật';
    } else {
      modeBadge.textContent = 'Stub';
      modeBadge.className = 'badge badge-warning';
      kpiEngine.textContent = 'Stub (Tạm)';
    }

    const dock = $('dsaInspectorBox');
    dock.classList.remove('inspector-flash');
    void dock.offsetWidth;
    dock.classList.add('inspector-flash');
  }

  async function apiFetch(url, options = {}) {
    const res = await fetch(url, {
      headers: { 'Content-Type': 'application/json' },
      ...options,
    });
    const data = await res.json();
    if (data.meta) updateInspector(data.meta);
    if (!res.ok || data.ok === false) {
      throw new Error(data.message || data.error || `Lỗi HTTP ${res.status}`);
    }
    return data;
  }

  // --- Quan ly Modal ---
  function openModal(id) {
    $(id).classList.remove('hidden');
  }

  function closeModal(id) {
    $(id).classList.add('hidden');
  }

  function initModals() {
    document.querySelectorAll('[data-close-modal]').forEach((btn) => {
      btn.addEventListener('click', () => closeModal(btn.dataset.closeModal));
    });
    document.querySelectorAll('.modal-backdrop').forEach((backdrop) => {
      backdrop.addEventListener('click', (e) => {
        if (e.target === backdrop) backdrop.classList.add('hidden');
      });
    });
    document.addEventListener('keydown', (e) => {
      if (e.key === 'Escape') {
        document.querySelectorAll('.modal-backdrop:not(.hidden)').forEach((m) => m.classList.add('hidden'));
        $('searchDropdown').classList.add('hidden');
      }
    });
  }

  // --- Quan ly Giao dien Sang / Toi & Tab ---
  function applyTheme(theme) {
    document.documentElement.setAttribute('data-theme', theme);
    $('themeToggleBtn').textContent = theme === 'dark' ? '☀️' : '🌙';
  }

  function initThemeAndTabs() {
    const savedTheme = localStorage.getItem('dsa_theme') || 'light';
    applyTheme(savedTheme);

    $('themeToggleBtn').addEventListener('click', () => {
      const current = document.documentElement.getAttribute('data-theme');
      const next = current === 'dark' ? 'light' : 'dark';
      applyTheme(next);
      localStorage.setItem('dsa_theme', next);
      if (chart10kInstance || chart100kInstance) loadBenchmark();
    });

    $('toggleInspector').addEventListener('change', (e) => {
      $('dsaInspectorBox').classList.toggle('collapsed', !e.target.checked);
    });

    document.querySelectorAll('.tab-btn').forEach((btn) => {
      btn.addEventListener('click', () => {
        const target = btn.dataset.tab;
        document.querySelectorAll('.tab-btn').forEach((b) => {
          const active = b.dataset.tab === target;
          b.classList.toggle('active', active);
          b.setAttribute('aria-selected', active ? 'true' : 'false');
        });
        document.querySelectorAll('.tab-panel').forEach((panel) => {
          panel.classList.toggle('active', panel.id === `tab-${target}`);
        });
        if (target === 'benchmark') {
          loadBenchmark();
        }
      });
    });
  }

  // --- KHO HANG (STOREFRONT GRID + TABLE VIEW) ---
  function stockBadgeHtml(stock) {
    if (stock <= 0) return '<span class="badge badge-danger">Hết hàng</span>';
    if (stock <= 5) return `<span class="badge badge-warning">Sắp hết (${stock})</span>`;
    return `<span class="badge badge-success">Còn ${stock}</span>`;
  }

  function updateProductKpis(products) {
    $('kpiTotalProducts').textContent = products.length;
    const totalStock = products.reduce((sum, p) => sum + (Number(p.stock) || 0), 0);
    $('kpiTotalStock').textContent = new Intl.NumberFormat('vi-VN').format(totalStock);
  }

  function renderProducts(products, updateKpi = false) {
    currentProducts = products;
    if (updateKpi) updateProductKpis(products);

    $('productCountLabel').textContent = `Đang hiển thị ${products.length} sản phẩm`;

    // 1. Render Grid View
    const gridEl = $('productsGridView');
    if (!products.length) {
      gridEl.innerHTML = '<div class="empty-cell" style="grid-column: 1 / -1;">Không có sản phẩm nào phù hợp.</div>';
    } else {
      gridEl.innerHTML = products
        .map((p) => {
          const art = getProductArtwork(p.category);
          const displayName = formatDisplayName(p.name);
          return `
            <article class="product-card">
              <div class="product-art ${art.cls}">
                <span class="product-cat-tag">${escapeHtml(p.category || 'OTHER')}</span>
                ${art.svg}
              </div>
              <div class="product-sku">${escapeHtml(p.sku)}</div>
              <h3 class="product-title" title="${escapeHtml(displayName)}">${escapeHtml(displayName)}</h3>
              <div class="product-card-footer">
                <div class="product-price-row">
                  <span class="product-price">${formatVnd(p.price)}</span>
                  ${stockBadgeHtml(p.stock)}
                </div>
                <div class="product-card-actions">
                  <button class="btn btn-primary btn-xs btn-quick-order" data-action="quick-order" data-sku="${escapeHtml(p.sku)}">Tạo đơn</button>
                  <button class="btn btn-outline btn-xs" data-action="edit" data-sku="${escapeHtml(p.sku)}">Sửa</button>
                  <button class="btn btn-danger btn-xs" data-action="delete" data-sku="${escapeHtml(p.sku)}">Xóa</button>
                </div>
              </div>
            </article>
          `;
        })
        .join('');
    }

    // 2. Render Table View
    const tbody = $('productsTableBody');
    if (!products.length) {
      tbody.innerHTML = '<tr><td colspan="6" class="empty-cell">Không có sản phẩm nào phù hợp.</td></tr>';
    } else {
      tbody.innerHTML = products
        .map(
          (p) => `
          <tr>
            <td><code>${escapeHtml(p.sku)}</code></td>
            <td><strong>${escapeHtml(formatDisplayName(p.name))}</strong></td>
            <td><span class="badge badge-neutral">${escapeHtml(p.category)}</span></td>
            <td class="text-right mono" style="color: var(--price); font-weight: 700;">${formatVnd(p.price)}</td>
            <td class="text-right">${stockBadgeHtml(p.stock)}</td>
            <td class="text-right">
              <div class="row-actions">
                <button class="btn btn-primary btn-xs" data-action="quick-order" data-sku="${escapeHtml(p.sku)}">Tạo đơn</button>
                <button class="btn btn-outline btn-xs" data-action="edit" data-sku="${escapeHtml(p.sku)}">Sửa giá/kho</button>
                <button class="btn btn-danger btn-xs" data-action="delete" data-sku="${escapeHtml(p.sku)}">Xóa</button>
              </div>
            </td>
          </tr>
        `
        )
        .join('');
    }
  }

  async function loadAllProducts() {
    try {
      const data = await apiFetch('/api/products');
      activeProductView = { type: 'all' };
      renderProducts(data.products || [], true);
    } catch (err) {
      showToast(err.message, 'error');
    }
  }

  async function lookupBySku(sku) {
    const cleanSku = (sku || '').trim();
    if (!cleanSku) {
      showToast('Vui lòng nhập mã SKU cần tra cứu.', 'error');
      return;
    }
    try {
      const data = await apiFetch(`/api/products/${encodeURIComponent(cleanSku)}`);
      activeProductView = { type: 'sku', sku: cleanSku };
      renderProducts(data.product ? [data.product] : [], false);
      $('searchDropdown').classList.add('hidden');
      showToast(`Đã tra cứu SKU ${cleanSku} qua HashTable.`, 'success');
    } catch (err) {
      renderProducts([], false);
      showToast(err.message, 'error');
    }
  }

  async function filterByPrice(minVal, maxVal) {
    const minP = String(minVal ?? '').trim();
    const maxP = String(maxVal ?? '').trim();
    if (minP === '' && maxP === '') {
      loadAllProducts();
      return;
    }
    const params = new URLSearchParams();
    if (minP !== '') params.set('minPrice', minP);
    if (maxP !== '') params.set('maxPrice', maxP);
    try {
      const data = await apiFetch(`/api/products?${params.toString()}`);
      activeProductView = { type: 'price', minP, maxP };
      renderProducts(data.products || [], false);
      showToast(`Lọc khoảng giá trả về ${(data.products || []).length} sản phẩm.`, 'success');
    } catch (err) {
      showToast(err.message, 'error');
    }
  }

  async function fetchPrefixDropdown(prefix) {
    const dropdown = $('searchDropdown');
    if (!prefix) {
      dropdown.classList.add('hidden');
      dropdown.innerHTML = '';
      loadAllProducts();
      return;
    }
    try {
      const data = await apiFetch(`/api/products?prefix=${encodeURIComponent(prefix)}&limit=8`);
      const items = data.products || [];
      activeProductView = { type: 'prefix', prefix };
      renderProducts(items, false);

      if (!items.length) {
        dropdown.innerHTML = '<div class="dropdown-empty">Không tìm thấy sản phẩm khớp tiền tố.</div>';
      } else {
        dropdown.innerHTML = items
          .map(
            (p) => `
            <div class="dropdown-item" role="option" data-pick-sku="${escapeHtml(p.sku)}">
              <div class="dropdown-item-left">
                <span class="dropdown-name">${escapeHtml(formatDisplayName(p.name))}</span>
                <span class="dropdown-meta">
                  <code>${escapeHtml(p.sku)}</code>
                  <span>• ${escapeHtml(p.category)}</span>
                  <span>• Kho: ${p.stock}</span>
                </span>
              </div>
              <span class="dropdown-price">${formatVnd(p.price)}</span>
            </div>
          `
          )
          .join('');
      }
      dropdown.classList.remove('hidden');
    } catch (err) {
      showToast(err.message, 'error');
    }
  }

  async function refreshActiveProductView() {
    try {
      if (activeProductView.type === 'sku') {
        const res = await fetch(`/api/products/${encodeURIComponent(activeProductView.sku)}`);
        const data = await res.json();
        if (res.ok && data.product) {
          renderProducts([data.product], false);
        }
      } else if (activeProductView.type === 'price') {
        const params = new URLSearchParams();
        if (activeProductView.minP !== '') params.set('minPrice', activeProductView.minP);
        if (activeProductView.maxP !== '') params.set('maxPrice', activeProductView.maxP);
        const res = await fetch(`/api/products?${params.toString()}`);
        const data = await res.json();
        if (res.ok) renderProducts(data.products || [], false);
      } else if (activeProductView.type === 'prefix') {
        const res = await fetch(`/api/products?prefix=${encodeURIComponent(activeProductView.prefix)}&limit=8`);
        const data = await res.json();
        if (res.ok) renderProducts(data.products || [], false);
      } else {
        const res = await fetch('/api/products');
        const data = await res.json();
        if (res.ok) renderProducts(data.products || [], true);
        return;
      }

      // Dong bo KPI tong san pham / tong ton kho ma khong ghi de thong bao hay Inspector
      const allRes = await fetch('/api/products');
      const allData = await allRes.json();
      if (allRes.ok) updateProductKpis(allData.products || []);
    } catch (_) {
      // Bo qua loi refresh ngam de khong anh huong toast thanh cong cua thao tac don hang
    }
  }

  function openEditModal(sku) {
    const prod = currentProducts.find((p) => p.sku === sku);
    if (!prod) return;
    editingProduct = prod;
    $('editModalSku').textContent = prod.sku;
    $('editModalName').textContent = formatDisplayName(prod.name);
    $('editPriceInput').value = prod.price;
    $('editStockDeltaInput').value = 5;
    $('editModalCurrentStock').textContent = prod.stock;
    openModal('modalEditProduct');
  }

  function openQuickOrderModal(sku = '') {
    $('orderSkuInput').value = sku;
    $('orderIdInput').value = `ORD-${Math.floor(100 + Math.random() * 900)}`;
    openModal('modalCreateOrder');
  }

  function openDeleteModal(sku) {
    const prod = currentProducts.find((p) => p.sku === sku);
    if (!prod) return;
    deletingProduct = prod;
    $('deleteModalSku').textContent = prod.sku;
    $('deleteModalName').textContent = formatDisplayName(prod.name);
    openModal('modalConfirmDelete');
  }

  function handleProductAction(e) {
    const btn = e.target.closest('button[data-action]');
    if (!btn) return;
    const action = btn.dataset.action;
    const sku = btn.dataset.sku;

    if (action === 'quick-order') {
      openQuickOrderModal(sku);
    } else if (action === 'edit') {
      openEditModal(sku);
    } else if (action === 'delete') {
      openDeleteModal(sku);
    }
  }

  function bindInventoryEvents() {
    // View Switcher (Grid <-> Table)
    $('btnViewGrid').addEventListener('click', () => {
      currentViewMode = 'grid';
      $('btnViewGrid').classList.add('active');
      $('btnViewTable').classList.remove('active');
      $('productsGridView').classList.remove('hidden');
      $('productsTableView').classList.add('hidden');
    });

    $('btnViewTable').addEventListener('click', () => {
      currentViewMode = 'table';
      $('btnViewTable').classList.add('active');
      $('btnViewGrid').classList.remove('active');
      $('productsTableView').classList.remove('hidden');
      $('productsGridView').classList.add('hidden');
    });

    // Header Search (Trie Prefix + SKU Lookup)
    $('globalSearchInput').addEventListener('input', (e) => {
      const val = e.target.value.trim();
      clearTimeout(prefixDebounceTimer);
      prefixDebounceTimer = setTimeout(() => fetchPrefixDropdown(val), 150);
    });

    $('globalSearchInput').addEventListener('keydown', (e) => {
      if (e.key === 'Enter') {
        e.preventDefault();
        lookupBySku($('globalSearchInput').value);
      }
    });

    $('btnHeaderSkuLookup').addEventListener('click', () => {
      lookupBySku($('globalSearchInput').value);
    });

    $('searchDropdown').addEventListener('click', (e) => {
      const item = e.target.closest('[data-pick-sku]');
      if (!item) return;
      const sku = item.dataset.pickSku;
      $('globalSearchInput').value = sku;
      lookupBySku(sku);
    });

    document.addEventListener('click', (e) => {
      if (!e.target.closest('#headerSearchWrap')) {
        $('searchDropdown').classList.add('hidden');
      }
    });

    // Price Preset Chips & Custom Filter
    document.querySelectorAll('.price-presets .chip').forEach((chip) => {
      chip.addEventListener('click', () => {
        document.querySelectorAll('.price-presets .chip').forEach((c) => c.classList.remove('active'));
        chip.classList.add('active');
        $('minPriceInput').value = chip.dataset.min;
        $('maxPriceInput').value = chip.dataset.max;
        filterByPrice(chip.dataset.min, chip.dataset.max);
      });
    });

    $('btnFilterPrice').addEventListener('click', () => {
      document.querySelectorAll('.price-presets .chip').forEach((c) => c.classList.remove('active'));
      filterByPrice($('minPriceInput').value, $('maxPriceInput').value);
    });

    $('btnRefreshProducts').addEventListener('click', () => {
      $('globalSearchInput').value = '';
      $('minPriceInput').value = '';
      $('maxPriceInput').value = '';
      document.querySelectorAll('.price-presets .chip').forEach((c, idx) => c.classList.toggle('active', idx === 0));
      loadAllProducts();
    });

    // Modals & Forms
    $('btnOpenAddProduct').addEventListener('click', () => openModal('modalAddProduct'));

    $('addProductForm').addEventListener('submit', async (e) => {
      e.preventDefault();
      const payload = {
        sku: $('newProdSku').value.trim(),
        name: $('newProdName').value.trim(),
        category: $('newProdCategory').value,
        price: Number($('newProdPrice').value),
        stock: Number($('newProdStock').value),
      };
      try {
        const data = await apiFetch('/api/products', {
          method: 'POST',
          body: JSON.stringify(payload),
        });
        showToast(data.message || 'Đã thêm sản phẩm mới.', 'success');
        e.target.reset();
        closeModal('modalAddProduct');
        loadAllProducts();
      } catch (err) {
        showToast(err.message, 'error');
      }
    });

    $('editPriceForm').addEventListener('submit', async (e) => {
      e.preventDefault();
      if (!editingProduct) return;
      const newPrice = Number($('editPriceInput').value);
      try {
        const data = await apiFetch(`/api/products/${encodeURIComponent(editingProduct.sku)}/price`, {
          method: 'PUT',
          body: JSON.stringify({ price: newPrice }),
        });
        showToast(data.message, 'success');
        closeModal('modalEditProduct');
        loadAllProducts();
      } catch (err) {
        showToast(err.message, 'error');
      }
    });

    $('editStockForm').addEventListener('submit', async (e) => {
      e.preventDefault();
      if (!editingProduct) return;
      const delta = Number($('editStockDeltaInput').value);
      try {
        const data = await apiFetch(`/api/products/${encodeURIComponent(editingProduct.sku)}/stock`, {
          method: 'PUT',
          body: JSON.stringify({ delta }),
        });
        showToast(data.message, 'success');
        closeModal('modalEditProduct');
        loadAllProducts();
      } catch (err) {
        showToast(err.message, 'error');
      }
    });

    $('btnConfirmDeleteProduct').addEventListener('click', async () => {
      if (!deletingProduct) return;
      const targetSku = deletingProduct.sku;
      try {
        const data = await apiFetch(`/api/products/${encodeURIComponent(targetSku)}`, { method: 'DELETE' });
        closeModal('modalConfirmDelete');
        deletingProduct = null;
        showToast(data.message || `Đã xóa sản phẩm ${targetSku}.`, 'success');
        loadAllProducts();
      } catch (err) {
        closeModal('modalConfirmDelete');
        deletingProduct = null;
        showToast(err.message, 'error');
      }
    });

    $('productsGridView').addEventListener('click', handleProductAction);
    $('productsTableBody').addEventListener('click', handleProductAction);

    // Undo & Save CSV
    $('btnUndo').addEventListener('click', async () => {
      try {
        const data = await apiFetch('/api/undo', { method: 'POST' });
        const msg = formatVietnameseMessage(data.message);
        showToast(msg.startsWith('Đã hoàn tác') ? msg : `Hoàn tác: ${msg}`, 'success');
        loadAllProducts();
      } catch (err) {
        showToast(err.message, 'error');
      }
    });

    $('btnSaveCsv').addEventListener('click', async () => {
      try {
        const data = await apiFetch('/api/save', { method: 'POST' });
        showToast(data.message, 'success');
      } catch (err) {
        showToast(err.message, 'error');
      }
    });
  }

  // --- DIEU PHOI DON HANG ---
  function priorityBadge(priority) {
    if (priority === 3) return '<span class="badge badge-danger">3 — Hỏa tốc</span>';
    if (priority === 2) return '<span class="badge badge-hot">2 — Ưu tiên</span>';
    return '<span class="badge badge-primary">1 — Thường</span>';
  }

  function statusBadge(status) {
    if (status === 'PROCESSED') return '<span class="badge badge-success">Đã xử lý</span>';
    if (status === 'CANCELLED') return '<span class="badge badge-danger">Đã hủy</span>';
    return '<span class="badge badge-primary">Đang chờ</span>';
  }

  function findTopPendingOrder(pendingOrders) {
    if (!pendingOrders.length) return null;
    let best = pendingOrders[0];
    for (let i = 1; i < pendingOrders.length; i++) {
      const o = pendingOrders[i];
      if (o.priority > best.priority || (o.priority === best.priority && o.createdAt < best.createdAt)) {
        best = o;
      }
    }
    return best;
  }

  function renderOrders(orders) {
    const pending = orders.filter((o) => o.status === 'PENDING');
    const history = orders.filter((o) => o.status !== 'PENDING');
    const topOrder = findTopPendingOrder(pending);

    $('orderPendingLabel').textContent = `Đơn đang chờ (PENDING): ${pending.length}`;
    $('orderHistoryLabel').textContent = `Đã xử lý / Đã hủy: ${history.length}`;

    // Hero card: Dinh Priority Queue
    const topContent = $('topOrderContent');
    if (!topOrder) {
      topContent.className = 'top-order-empty';
      topContent.textContent = 'Chưa có đơn hàng PENDING kế tiếp.';
      $('btnProcessNextOrder').disabled = true;
    } else {
      topContent.className = 'top-order-card-inner';
      topContent.innerHTML = `
        <div>
          <div style="display:flex; align-items:center; gap:6px; margin-bottom:3px;">
            <code class="mono">${escapeHtml(topOrder.orderId)}</code>
            ${priorityBadge(topOrder.priority)}
          </div>
          <div style="font-size:0.8rem; color:var(--text-muted);">
            SKU: <code>${escapeHtml(topOrder.sku)}</code> • SL: <strong>${topOrder.quantity}</strong>
          </div>
        </div>
        <span class="badge badge-primary">Đỉnh Heap</span>
      `;
      $('btnProcessNextOrder').disabled = false;
    }

    // Pending Orders List
    const pendingEl = $('pendingOrdersList');
    if (!pending.length) {
      pendingEl.innerHTML = `
        <div class="orders-empty-state">
          <div class="orders-empty-icon" aria-hidden="true">
            <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.6" stroke-linecap="round" stroke-linejoin="round">
              <path d="M21 8a2 2 0 0 0-1-1.73l-7-4a2 2 0 0 0-2 0l-7 4A2 2 0 0 0 3 8v8a2 2 0 0 0 1 1.73l7 4a2 2 0 0 0 2 0l7-4A2 2 0 0 0 21 16Z" />
              <path d="m3.3 7 8.7 5 8.7-5" />
              <path d="M12 22V12" />
            </svg>
          </div>
          <p class="orders-empty-text">Chưa có đơn hàng nào. Bấm 'Tạo đơn' trên sản phẩm hoặc nút '+ Tạo đơn' để bắt đầu.</p>
        </div>
      `;
    } else {
      pendingEl.innerHTML = pending
        .map((o) => {
          const isHead = topOrder && o.orderId === topOrder.orderId;
          return `
            <div class="order-item-card ${isHead ? 'is-head' : ''}">
              <div class="order-item-top">
                <div style="display:flex; align-items:center; gap:6px;">
                  <code class="mono">${escapeHtml(o.orderId)}</code>
                  ${isHead ? '<span class="badge badge-primary">Kế tiếp</span>' : ''}
                </div>
                ${priorityBadge(o.priority)}
              </div>
              <div class="order-item-bottom">
                <span>SKU: <code>${escapeHtml(o.sku)}</code> • SL: <strong>${o.quantity}</strong></span>
                <div class="row-actions">
                  ${
                    o.priority < 3
                      ? `<button class="btn btn-outline btn-xs" data-order-action="upgrade" data-id="${escapeHtml(o.orderId)}" data-next="${o.priority + 1}">Nâng (${o.priority + 1})</button>`
                      : ''
                  }
                  <button class="btn btn-danger btn-xs" data-order-action="cancel" data-id="${escapeHtml(o.orderId)}">Hủy đơn</button>
                </div>
              </div>
            </div>
          `;
        })
        .join('');
    }

    // History Orders List
    const historyEl = $('historyOrdersList');
    if (!history.length) {
      historyEl.innerHTML = '<div class="empty-cell">Chưa có lịch sử đơn hàng.</div>';
    } else {
      historyEl.innerHTML = history
        .map(
          (o) => `
          <div class="order-item-card">
            <div class="order-item-top">
              <code class="mono">${escapeHtml(o.orderId)}</code>
              ${statusBadge(o.status)}
            </div>
            <div class="order-item-bottom">
              <span>SKU: <code>${escapeHtml(o.sku)}</code> • SL: <strong>${o.quantity}</strong></span>
              ${priorityBadge(o.priority)}
            </div>
          </div>
        `
        )
        .join('');
    }
  }

  async function loadOrders() {
    try {
      const data = await apiFetch('/api/orders');
      renderOrders(data.orders || []);
    } catch (err) {
      showToast(err.message, 'error');
    }
  }

  function bindOrderEvents() {
    $('btnRefreshOrders').addEventListener('click', loadOrders);
    $('btnOpenCreateOrder').addEventListener('click', () => openQuickOrderModal(''));

    $('createOrderForm').addEventListener('submit', async (e) => {
      e.preventDefault();
      const payload = {
        orderId: $('orderIdInput').value.trim(),
        sku: $('orderSkuInput').value.trim(),
        quantity: Number($('orderQtyInput').value),
        priority: Number($('orderPriorityInput').value),
      };
      try {
        const data = await apiFetch('/api/orders', {
          method: 'POST',
          body: JSON.stringify(payload),
        });
        showToast(data.message || 'Đã tạo đơn hàng mới.', 'success');
        closeModal('modalCreateOrder');
        loadOrders();
        refreshActiveProductView();
      } catch (err) {
        showToast(err.message, 'error');
      }
    });

    $('btnProcessNextOrder').addEventListener('click', async () => {
      if ($('btnProcessNextOrder').disabled) return;
      try {
        const data = await apiFetch('/api/orders/process', { method: 'POST' });
        const ord = data.order;
        showToast(`Đã xử lý đơn ${ord.orderId} (SKU: ${ord.sku}, Ưu tiên: ${ord.priority}).`, 'success');
        loadOrders();
      } catch (err) {
        showToast(err.message, 'error');
      }
    });

    $('pendingOrdersList').addEventListener('click', async (e) => {
      const btn = e.target.closest('button[data-order-action]');
      if (!btn) return;
      const action = btn.dataset.orderAction;
      const orderId = btn.dataset.id;

      try {
        if (action === 'cancel') {
          const data = await apiFetch(`/api/orders/${encodeURIComponent(orderId)}/cancel`, { method: 'PUT' });
          showToast(data.message, 'success');
          loadOrders();
          refreshActiveProductView();
        } else if (action === 'upgrade') {
          const nextPriority = Number(btn.dataset.next);
          const data = await apiFetch(`/api/orders/${encodeURIComponent(orderId)}/priority`, {
            method: 'PUT',
            body: JSON.stringify({ priority: nextPriority }),
          });
          showToast(data.message, 'success');
          loadOrders();
        }
      } catch (err) {
        showToast(err.message, 'error');
      }
    });
  }

  // --- TAB 2: BENCHMARK ---
  const OPERATION_LABELS_VI = {
    bulk_load_products: 'Nạp sản phẩm (bulkLoad)',
    bulk_load_orders: 'Nạp đơn (Floyd Heapify)',
    sku_lookup: 'MC1: Tra cứu SKU',
    price_range: 'MC2: Lọc khoảng giá',
    price_range_wide: 'MC2 (rộng): Lọc giá',
    price_range_narrow: 'MC2 (hẹp): Lọc giá',
    autocomplete: 'R3: Gợi ý tiền tố',
    order_dispatch: 'R4: Xử lý đơn ưu tiên',
    order_push: 'R4: push (từ rỗng)',
    order_pop_max: 'R4: popMax (xử lý đơn)',
    order_cancel: 'R4: cancelOrder',
    order_update_prio: 'R4: updatePriority',
    add_product: 'MC1/2: addProduct',
    update_price: 'MC1/2: updatePrice',
    undo_stack_pure: 'R5: UndoStack thuần',
    engine_undo: 'R5: Engine::undo',
  };

  function formatMs(val) {
    return typeof val === 'number' && Number.isFinite(val) ? val.toFixed(6) : '—';
  }

  function normalizeBenchmarkRow(r) {
    const datasetSize = Number(r.dataset_size) || 0;
    const ops = typeof r.ops === 'number'
      ? r.ops
      : (typeof r.queries === 'number' ? r.queries : 0);
    const avgK = typeof r.avg_k === 'number' && Number.isFinite(r.avg_k) ? r.avg_k : null;
    const baseAvg = typeof r.baseline_avg_ms === 'number' && Number.isFinite(r.baseline_avg_ms)
      ? r.baseline_avg_ms
      : (typeof r.baseline_ms === 'number' && Number.isFinite(r.baseline_ms) ? r.baseline_ms : null);
    const baseWorst = typeof r.baseline_worst_ms === 'number' && Number.isFinite(r.baseline_worst_ms)
      ? r.baseline_worst_ms
      : null;
    const dsaAvg = typeof r.dsa_avg_ms === 'number' && Number.isFinite(r.dsa_avg_ms)
      ? r.dsa_avg_ms
      : (typeof r.dsa_ms === 'number' && Number.isFinite(r.dsa_ms) ? r.dsa_ms : null);
    const dsaWorst = typeof r.dsa_worst_ms === 'number' && Number.isFinite(r.dsa_worst_ms)
      ? r.dsa_worst_ms
      : null;
    const ratio = typeof r.speedup === 'number' && Number.isFinite(r.speedup)
      ? r.speedup
      : (baseAvg !== null && dsaAvg !== null && dsaAvg > 0 ? baseAvg / dsaAvg : null);

    return {
      datasetSize,
      operation: r.operation || '',
      label: OPERATION_LABELS_VI[r.operation] || r.label || r.operation || '—',
      ops,
      avgK,
      baseAvg,
      baseWorst,
      dsaAvg,
      dsaWorst,
      ratio,
    };
  }

  function renderBenchmarkChart(canvasId, prevInstance, rows) {
    const ctx = $(canvasId).getContext('2d');
    if (prevInstance) prevInstance.destroy();

    const isDark = document.documentElement.getAttribute('data-theme') === 'dark';
    const textColor = isDark ? '#CBD5E1' : '#334155';
    const gridColor = isDark ? 'rgba(148, 163, 184, 0.14)' : 'rgba(15, 23, 42, 0.07)';

    const labels = rows.map((r) => r.label);
    const hasDsa = rows.some((r) => typeof r.dsaAvg === 'number' && Number.isFinite(r.dsaAvg));

    const datasets = [
      {
        label: 'Baseline Avg (ms)',
        data: rows.map((r) => (typeof r.baseAvg === 'number' && Number.isFinite(r.baseAvg) && r.baseAvg > 0 ? r.baseAvg : null)),
        backgroundColor: 'rgba(100, 116, 139, 0.78)',
        borderRadius: 6,
        borderSkipped: false,
      },
    ];

    if (hasDsa) {
      datasets.push({
        label: 'DSA Core Avg (ms)',
        data: rows.map((r) => (typeof r.dsaAvg === 'number' && Number.isFinite(r.dsaAvg) && r.dsaAvg > 0 ? r.dsaAvg : null)),
        backgroundColor: 'rgba(37, 99, 235, 0.88)',
        borderRadius: 6,
        borderSkipped: false,
      });
    }

    return new Chart(ctx, {
      type: 'bar',
      data: { labels, datasets },
      options: {
        responsive: true,
        maintainAspectRatio: false,
        plugins: {
          legend: { labels: { color: textColor, font: { family: 'Plus Jakarta Sans', weight: '600' } } },
          tooltip: {
            callbacks: {
              label: (context) => `${context.dataset.label}: ${formatMs(context.parsed.y)} ms`,
            },
          },
        },
        scales: {
          x: {
            ticks: { color: textColor, maxRotation: 40, minRotation: 20, font: { size: 10 } },
            grid: { display: false },
          },
          y: {
            type: 'logarithmic',
            ticks: {
              color: textColor,
              callback: (val) => {
                const num = Number(val);
                if (!Number.isFinite(num) || num <= 0) return '';
                if (num >= 1) return String(num);
                if (num >= 0.01) return num.toFixed(2).replace(/0+$/, '').replace(/\.$/, '');
                return num.toFixed(5).replace(/0+$/, '').replace(/\.$/, '');
              },
            },
            grid: { color: gridColor },
            title: { display: true, text: 'Thời gian trung bình (ms — thang log)', color: textColor },
          },
        },
      },
    });
  }

  async function loadBenchmark() {
    try {
      const res = await fetch('/api/benchmark');
      if (!res.ok) throw new Error('Không thể tải dữ liệu benchmark_results.json');
      const data = await res.json();
      const rawResults = Array.isArray(data.results_median)
        ? data.results_median
        : (Array.isArray(data.results) ? data.results : []);
      const results = rawResults.map(normalizeBenchmarkRow);

      const anyDsaMissing = results.some((r) => r.dsaAvg === null);
      const notice = $('benchmarkModeNotice');
      if (anyDsaMissing || data.mode === 'baseline_only') {
        notice.textContent = 'Ghi chú: Chờ tích hợp DSA Core để đo đối chứng — hiện tại chỉ hiển thị số liệu Baseline thực đo.';
        notice.classList.remove('hidden');
      } else {
        notice.classList.add('hidden');
      }

      const insightEl = $('benchmarkGrowthInsight');
      if (insightEl && typeof data.peak_rss_mb_100k === 'number') {
        const trieMem = data.trie_memory_100k && typeof data.trie_memory_100k.total_estimated_mb === 'number'
          ? ` (trong đó riêng Trie ước tính <strong>${data.trie_memory_100k.total_estimated_mb.toFixed(2)} MB</strong> / ${new Intl.NumberFormat('vi-VN').format(data.trie_memory_100k.unique_nodes || 0)} nút)`
          : '';
        insightEl.innerHTML =
          'Khi quy mô dữ liệu tăng gấp 10 lần (10.000 → 100.000 bản ghi), thời gian Baseline tuyến tính tăng xấp xỉ <strong>10×</strong>. ' +
          `Peak RSS ở mốc 100k đạt <strong>${data.peak_rss_mb_100k.toFixed(2)} MB</strong>${trieMem}.`;
      }

      const BULK_OPS = new Set(['bulk_load_products', 'bulk_load_orders']);
      const rows10k = results.filter((r) => r.datasetSize === 10000 && !BULK_OPS.has(r.operation));
      const rows100k = results.filter((r) => r.datasetSize === 100000 && !BULK_OPS.has(r.operation));

      chart10kInstance = renderBenchmarkChart('chart10k', chart10kInstance, rows10k);
      chart100kInstance = renderBenchmarkChart('chart100k', chart100kInstance, rows100k);

      const tbody = $('benchmarkTableBody');
      if (!results.length) {
        tbody.innerHTML = '<tr><td colspan="9" class="empty-cell">Không có dữ liệu benchmark.</td></tr>';
        return;
      }

      tbody.innerHTML = results
        .map((r) => {
          const avgKText = r.avgK !== null ? r.avgK.toFixed(2) : '—';
          const ratioText = r.ratio !== null ? `${r.ratio.toFixed(2)}×` : '—';
          return `
            <tr>
              <td><strong>${new Intl.NumberFormat('vi-VN').format(r.datasetSize)}</strong> bản ghi</td>
              <td>${escapeHtml(r.label)}</td>
              <td class="text-right mono">${new Intl.NumberFormat('vi-VN').format(r.ops)}</td>
              <td class="text-right mono">${avgKText}</td>
              <td class="text-right mono">${formatMs(r.baseAvg)}</td>
              <td class="text-right mono">${formatMs(r.baseWorst)}</td>
              <td class="text-right mono">${r.dsaAvg !== null ? formatMs(r.dsaAvg) : '<span class="badge badge-warning">Chờ đối chứng</span>'}</td>
              <td class="text-right mono">${formatMs(r.dsaWorst)}</td>
              <td class="text-right mono"><strong>${ratioText}</strong></td>
            </tr>
          `;
        })
        .join('');
    } catch (err) {
      showToast(err.message, 'error');
    }
  }

  // --- Khoi tao ---
  document.addEventListener('DOMContentLoaded', () => {
    initThemeAndTabs();
    initModals();
    bindInventoryEvents();
    bindOrderEvents();
    $('btnReloadBenchmark').addEventListener('click', loadBenchmark);
    $('toastBanner').addEventListener('click', () => {
      if (toastHideTimer) {
        clearTimeout(toastHideTimer);
        toastHideTimer = null;
      }
      $('toastBanner').classList.add('hidden');
    });

    loadAllProducts();
    loadOrders();
  });
})();
