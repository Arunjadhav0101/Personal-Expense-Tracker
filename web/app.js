/* =========================================================================
 * Personal Expense Tracker — Web UI Logic
 * Mirrors the data model, validation, Indian currency formatting, and
 * 80% / 100% budget alert thresholds from the C11 console application.
 * ========================================================================= */

(function () {
  'use strict';

  const STORAGE_KEY = 'pet_web_state_v1';
  const THEME_KEY = 'pet_web_theme';

  const CATEGORIES = [
    { name: 'Food', color: '#4f46e5' },
    { name: 'Transportation', color: '#0ea5e9' },
    { name: 'Shopping', color: '#ec4899' },
    { name: 'Education', color: '#8b5cf6' },
    { name: 'Healthcare', color: '#10b981' },
    { name: 'Entertainment', color: '#f59e0b' },
    { name: 'Bills', color: '#ef4444' },
    { name: 'Other', color: '#64748b' }
  ];

  const MONTHS = [
    'January', 'February', 'March', 'April', 'May', 'June',
    'July', 'August', 'September', 'October', 'November', 'December'
  ];

  const VIEW_META = {
    dashboard: {
      title: 'Dashboard',
      subtitle: 'Overview of your income, expenses, and budget'
    },
    transactions: {
      title: 'Transactions',
      subtitle: 'Search, filter, export, and manage all records'
    },
    add: {
      title: 'Add Record',
      subtitle: 'Create a validated income or expense entry'
    },
    reports: {
      title: 'Monthly Report',
      subtitle: 'Income, expenses, savings rate, and highest expense'
    },
    categories: {
      title: 'Category-wise Spending',
      subtitle: 'Track where your money goes across 8 categories'
    },
    budget: {
      title: 'Budget Management',
      subtitle: 'Set monthly limits with 80% warning and 100% alert rules'
    }
  };

  function getTodayISO() {
    const now = new Date();
    const y = now.getFullYear();
    const m = String(now.getMonth() + 1).padStart(2, '0');
    const d = String(now.getDate()).padStart(2, '0');
    return `${y}-${m}-${d}`;
  }

  function getCurrentMonthISO() {
    return getTodayISO().slice(0, 7);
  }

  function createSampleState() {
    const ym = getCurrentMonthISO();
    const [year, month] = ym.split('-').map(Number);
    const d = (day) => `${ym}-${String(Math.min(day, daysInMonth(year, month))).padStart(2, '0')}`;

    return {
      transactions: [
        { id: 1, type: 'INC', category: 'Other', title: 'Salary', desc: 'Monthly salary deposit', amount: 25000, date: d(1) },
        { id: 2, type: 'EXP', category: 'Food', title: 'Groceries & Lunch', desc: 'Supermarket and canteen', amount: 3500, date: d(5) },
        { id: 3, type: 'EXP', category: 'Bills', title: 'Electricity & WiFi', desc: 'Monthly utilities', amount: 2800, date: d(8) },
        { id: 4, type: 'EXP', category: 'Education', title: 'MCA Books & Lab', desc: 'Data structures textbook', amount: 2200, date: d(12) },
        { id: 5, type: 'EXP', category: 'Transportation', title: 'Metro Pass & Auto', desc: 'College commute', amount: 1500, date: d(16) },
        { id: 6, type: 'EXP', category: 'Shopping', title: 'Winter Jacket', desc: 'Seasonal apparel', amount: 1200, date: d(19) },
        { id: 7, type: 'EXP', category: 'Entertainment', title: 'Movie & Streaming', desc: 'Weekend show', amount: 500, date: d(21) },
        { id: 8, type: 'EXP', category: 'Healthcare', title: 'Pharmacy', desc: 'Vitamins and medicine', amount: 300, date: d(23) }
      ],
      nextId: 9,
      budget: {
        isSet: true,
        amount: 15000,
        year,
        month,
        updatedOn: getTodayISO()
      },
      asciiCurrency: false
    };
  }

  function loadState() {
    try {
      const raw = localStorage.getItem(STORAGE_KEY);
      if (!raw) return createSampleState();
      const parsed = JSON.parse(raw);
      if (!Array.isArray(parsed.transactions)) return createSampleState();
      return {
        transactions: parsed.transactions,
        nextId: Number(parsed.nextId) || 1,
        budget: parsed.budget && typeof parsed.budget === 'object'
          ? parsed.budget
          : { isSet: false, amount: 0, year: 0, month: 0, updatedOn: '' },
        asciiCurrency: Boolean(parsed.asciiCurrency)
      };
    } catch {
      return createSampleState();
    }
  }

  function saveState() {
    try {
      localStorage.setItem(STORAGE_KEY, JSON.stringify(state));
    } catch {
      showToast('Warning: Could not persist data to browser storage.', 'warn');
    }
  }

  let state = loadState();
  let activeView = 'dashboard';
  let addType = 'EXP';
  let categoryScope = 'month';
  let pendingConfirmCallback = null;
  let toastTimer = null;

  /* ---------------- Utility Helpers ---------------- */

  function isLeapYear(year) {
    return (year % 4 === 0 && year % 100 !== 0) || (year % 400 === 0);
  }

  function daysInMonth(year, month) {
    const days = [31, isLeapYear(year) ? 29 : 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31];
    return days[month - 1] || 0;
  }

  function isValidDateString(str) {
    if (!/^\d{4}-\d{2}-\d{2}$/.test(str)) return false;
    const [y, m, d] = str.split('-').map(Number);
    if (y < 1900 || y > 2100 || m < 1 || m > 12) return false;
    return d >= 1 && d <= daysInMonth(y, m);
  }

  function formatMonthLabel(year, month) {
    return `${MONTHS[month - 1] || 'Invalid'} ${year}`;
  }

  function formatYearMonth(year, month) {
    return `${year}-${String(month).padStart(2, '0')}`;
  }

  function parseYearMonth(str) {
    if (!str || !/^\d{4}-\d{2}$/.test(str)) {
      const [y, m] = getCurrentMonthISO().split('-').map(Number);
      return { year: y, month: m };
    }
    const [year, month] = str.split('-').map(Number);
    return { year, month };
  }

  function formatCurrency(amount) {
    const symbol = state.asciiCurrency ? 'Rs.' : '₹';
    const isNeg = amount < 0;
    const raw = Math.abs(amount).toFixed(2);
    const nonZero = raw !== '0.00';
    const [intPart, fracPart] = raw.split('.');

    let grouped = '';
    for (let i = 0; i < intPart.length; i++) {
      grouped += intPart[i];
      const rem = intPart.length - 1 - i;
      if (rem >= 3 && (rem === 3 || (rem - 3) % 2 === 0)) {
        grouped += ',';
      }
    }

    const sign = isNeg && nonZero ? '-' : '';
    const dec = fracPart === '00' ? '' : `.${fracPart}`;
    return `${sign}${symbol}${grouped}${dec}`;
  }

  function escapeHtml(text) {
    return String(text).replace(/[&<>"']/g, (ch) => ({
      '&': '&amp;',
      '<': '&lt;',
      '>': '&gt;',
      '"': '&quot;',
      "'": '&#39;'
    }[ch]));
  }

  function getCategoryColor(name) {
    const found = CATEGORIES.find((c) => c.name === name);
    return found ? found.color : '#64748b';
  }

  /* ---------------- Calculations ---------------- */

  function computeTotals() {
    let totalIncome = 0;
    let totalExpense = 0;
    for (const txn of state.transactions) {
      if (txn.type === 'INC') totalIncome += txn.amount;
      else totalExpense += txn.amount;
    }
    return { totalIncome, totalExpense, balance: totalIncome - totalExpense };
  }

  function computeSummary(filterYear, filterMonth) {
    const byMonth = filterYear != null && filterMonth != null;
    const summary = {
      totalIncome: 0,
      totalExpense: 0,
      savings: 0,
      incomeCount: 0,
      expenseCount: 0,
      highestExpense: null,
      categoryTotals: {},
      categoryCounts: {}
    };

    for (const cat of CATEGORIES) {
      summary.categoryTotals[cat.name] = 0;
      summary.categoryCounts[cat.name] = 0;
    }

    for (const txn of state.transactions) {
      if (byMonth) {
        const [y, m] = txn.date.split('-').map(Number);
        if (y !== filterYear || m !== filterMonth) continue;
      }

      if (txn.type === 'INC') {
        summary.totalIncome += txn.amount;
        summary.incomeCount++;
      } else {
        const cat = summary.categoryTotals[txn.category] !== undefined ? txn.category : 'Other';
        summary.totalExpense += txn.amount;
        summary.expenseCount++;
        summary.categoryTotals[cat] += txn.amount;
        summary.categoryCounts[cat] += 1;

        if (!summary.highestExpense || txn.amount > summary.highestExpense.amount) {
          summary.highestExpense = txn;
        }
      }
    }

    summary.savings = summary.totalIncome - summary.totalExpense;
    return summary;
  }

  function evaluateBudget(year, month) {
    if (!state.budget.isSet || state.budget.amount <= 0) {
      return { level: 'NOT_SET', spent: 0, remaining: 0, ratio: 0 };
    }
    const summary = computeSummary(year, month);
    const spent = summary.totalExpense;
    const remaining = state.budget.amount - spent;
    const ratio = spent / state.budget.amount;

    let level = 'OK';
    if (ratio > 1.0) level = 'EXCEEDED';
    else if (ratio >= 0.8) level = 'WARNING';

    return { level, spent, remaining, ratio };
  }

  function formatBudgetAlertText(ev, year, month) {
    const pct = (ev.ratio * 100).toFixed(1);
    const label = formatMonthLabel(year, month);
    if (ev.level === 'EXCEEDED') {
      return `[ALERT] ${label} budget exceeded (${pct}% used — over by ${formatCurrency(-ev.remaining)}).`;
    }
    if (ev.level === 'WARNING') {
      return `[WARNING] You have used ${pct}% of your ${label} budget (${formatCurrency(ev.remaining)} remaining).`;
    }
    if (ev.level === 'OK') {
      return `[OK] Spending is within your ${label} budget (${pct}% used).`;
    }
    return `No monthly budget is set yet.`;
  }

  /* ---------------- UI Helpers ---------------- */

  function showToast(message, kind = 'ok', actionLabel = '', actionFn = null) {
    const el = document.getElementById('toast');
    const textEl = document.getElementById('toastText');
    const actionBtn = document.getElementById('toastActionBtn');

    el.className = `toast ${kind}`;
    textEl.textContent = message;

    if (actionLabel && typeof actionFn === 'function') {
      actionBtn.textContent = actionLabel;
      actionBtn.classList.remove('hidden');
      actionBtn.onclick = () => {
        hideToast();
        actionFn();
      };
    } else {
      actionBtn.classList.add('hidden');
      actionBtn.onclick = null;
    }

    clearTimeout(toastTimer);
    if (kind === 'ok') {
      toastTimer = setTimeout(hideToast, 4500);
    }
  }

  function hideToast() {
    document.getElementById('toast').classList.add('hidden');
  }

  function openConfirm(title, message, onConfirm) {
    document.getElementById('confirmTitle').textContent = title;
    document.getElementById('confirmMessage').textContent = message;
    pendingConfirmCallback = onConfirm;
    document.getElementById('confirmModal').classList.remove('hidden');
  }

  function closeConfirm() {
    pendingConfirmCallback = null;
    document.getElementById('confirmModal').classList.add('hidden');
  }

  function switchView(viewName) {
    if (!VIEW_META[viewName]) return;
    activeView = viewName;

    document.querySelectorAll('.view').forEach((v) => v.classList.remove('active'));
    document.getElementById(`view-${viewName}`).classList.add('active');

    document.querySelectorAll('.nav-item').forEach((btn) => {
      btn.classList.toggle('active', btn.dataset.view === viewName);
    });

    document.getElementById('pageTitle').textContent = VIEW_META[viewName].title;
    document.getElementById('pageSubtitle').textContent = VIEW_META[viewName].subtitle;

    renderAll();
  }

  function applyTheme(theme) {
    document.documentElement.setAttribute('data-theme', theme);
    const btn = document.getElementById('themeToggleBtn');
    btn.textContent = theme === 'dark' ? '☀️ Light Mode' : '🌙 Dark Mode';
    try {
      localStorage.setItem(THEME_KEY, theme);
    } catch {
      /* ignore */
    }
  }

  /* ---------------- Rendering: Shared Table ---------------- */

  function renderTransactionTable(rows, containerEl, allowDelete) {
    if (!rows.length) {
      containerEl.innerHTML = `<div class="empty-state">No transactions found. Add an income or expense record to get started.</div>`;
      return;
    }

    const html = `
      <table class="data-table">
        <thead>
          <tr>
            <th>ID</th>
            <th>Type</th>
            <th>Category</th>
            <th>Title &amp; Notes</th>
            <th>Amount</th>
            <th>Date</th>
            ${allowDelete ? '<th>Action</th>' : ''}
          </tr>
        </thead>
        <tbody>
          ${rows.map((txn) => {
            const isInc = txn.type === 'INC';
            const catLabel = isInc ? txn.title.toUpperCase() : txn.category.toUpperCase();
            return `
              <tr>
                <td class="text-muted">#${txn.id}</td>
                <td>
                  <span class="badge ${isInc ? 'badge-inc' : 'badge-exp'}">${txn.type}</span>
                </td>
                <td>
                  <span class="badge badge-neutral">${escapeHtml(catLabel)}</span>
                </td>
                <td>
                  <div class="cell-title">${escapeHtml(txn.title)}</div>
                  ${txn.desc ? `<div class="cell-desc">${escapeHtml(txn.desc)}</div>` : ''}
                </td>
                <td class="cell-num ${isInc ? 'text-success' : 'text-danger'}">
                  ${isInc ? '+' : '-'}${formatCurrency(txn.amount)}
                </td>
                <td class="cell-date">${txn.date}</td>
                ${allowDelete ? `
                  <td>
                    <button type="button" class="btn btn-danger-outline btn-sm" data-delete-id="${txn.id}">
                      Delete
                    </button>
                  </td>
                ` : ''}
              </tr>
            `;
          }).join('')}
        </tbody>
      </table>
    `;

    containerEl.innerHTML = html;

    if (allowDelete) {
      containerEl.querySelectorAll('[data-delete-id]').forEach((btn) => {
        btn.addEventListener('click', () => {
          const id = Number(btn.dataset.deleteId);
          const txn = state.transactions.find((t) => t.id === id);
          if (!txn) return;
          openConfirm(
            `Delete Transaction #${id}?`,
            `Remove "${txn.title}" (${formatCurrency(txn.amount)} on ${txn.date}) permanently?`,
            () => {
              state.transactions = state.transactions.filter((t) => t.id !== id);
              saveState();
              showToast(`Deleted transaction #${id}.`, 'ok');
              renderAll();
            }
          );
        });
      });
    }
  }

  /* ---------------- Rendering: Dashboard ---------------- */

  function renderDonut(categoryTotals, totalExpense) {
    const donutEl = document.getElementById('donutChart');
    const legendEl = document.getElementById('donutLegend');
    const size = 180;
    const stroke = 26;
    const radius = (size - stroke) / 2;
    const circumference = 2 * Math.PI * radius;

    const entries = CATEGORIES
      .map((c) => ({ name: c.name, color: c.color, value: categoryTotals[c.name] || 0 }))
      .filter((e) => e.value > 0)
      .sort((a, b) => b.value - a.value);

    if (totalExpense <= 0 || !entries.length) {
      donutEl.innerHTML = `
        <svg viewBox="0 0 ${size} ${size}" width="${size}" height="${size}">
          <circle cx="${size / 2}" cy="${size / 2}" r="${radius}"
            fill="none" stroke="var(--border)" stroke-width="${stroke}" />
        </svg>
        <div class="donut-center">
          <span class="donut-center-label">Expenses</span>
          <span class="donut-center-value">${formatCurrency(0)}</span>
        </div>
      `;
      legendEl.innerHTML = `<div class="empty-state" style="padding: 12px 0;">No expenses recorded for this month.</div>`;
      return;
    }

    let offset = 0;
    const segments = entries.map((e) => {
      const fraction = e.value / totalExpense;
      const dash = fraction * circumference;
      const seg = `<circle cx="${size / 2}" cy="${size / 2}" r="${radius}"
        fill="none" stroke="${e.color}" stroke-width="${stroke}"
        stroke-dasharray="${dash} ${circumference - dash}"
        stroke-dashoffset="${-offset}"
        transform="rotate(-90 ${size / 2} ${size / 2})" />`;
      offset += dash;
      return seg;
    }).join('');

    donutEl.innerHTML = `
      <svg viewBox="0 0 ${size} ${size}" width="${size}" height="${size}">
        ${segments}
      </svg>
      <div class="donut-center">
        <span class="donut-center-label">Spent</span>
        <span class="donut-center-value">${formatCurrency(totalExpense)}</span>
      </div>
    `;

    legendEl.innerHTML = entries.map((e) => {
      const pct = ((e.value / totalExpense) * 100).toFixed(1);
      return `
        <div class="legend-row">
          <div class="legend-left">
            <span class="legend-dot" style="background: ${e.color}"></span>
            <span class="legend-name">${escapeHtml(e.name)}</span>
          </div>
          <span class="legend-val">${formatCurrency(e.value)} (${pct}%)</span>
        </div>
      `;
    }).join('');
  }

  function renderBudgetMeterHtml(ev) {
    if (ev.level === 'NOT_SET') {
      return `
        <div class="empty-state">
          No monthly budget configured yet.<br />
          <button type="button" class="link-btn" style="margin-top:8px;" data-inline-goto="budget">Set Monthly Budget →</button>
        </div>
      `;
    }

    const pct = ev.ratio * 100;
    const colorClass = ev.level === 'EXCEEDED' ? 'text-danger'
      : ev.level === 'WARNING' ? 'text-warning' : 'text-success';
    const fillColor = ev.level === 'EXCEEDED' ? 'var(--danger)'
      : ev.level === 'WARNING' ? 'var(--warning)' : 'var(--success)';
    const badgeLabel = ev.level === 'EXCEEDED' ? 'EXCEEDED'
      : ev.level === 'WARNING' ? '80% WARNING' : 'ON TRACK';
    const badgeClass = ev.level === 'EXCEEDED' ? 'badge-exp'
      : ev.level === 'WARNING' ? 'badge-warn' : 'badge-inc';

    return `
      <div class="budget-headline">
        <div>
          <div class="kpi-label">${formatMonthLabel(state.budget.year, state.budget.month)}</div>
          <div class="budget-pct ${colorClass}">${pct.toFixed(1)}%</div>
        </div>
        <span class="badge ${badgeClass}">${badgeLabel}</span>
      </div>

      <div class="progress-track" title="Vertical line marks 80% warning threshold">
        <div class="progress-fill" style="width: ${Math.min(100, Math.max(0, pct))}%; background: ${fillColor}"></div>
        <div class="progress-marker-80"></div>
      </div>

      <div class="budget-stats">
        <div class="budget-stat">
          <div class="budget-stat-label">Budget</div>
          <div class="budget-stat-value">${formatCurrency(state.budget.amount)}</div>
        </div>
        <div class="budget-stat">
          <div class="budget-stat-label">Spent</div>
          <div class="budget-stat-value text-danger">${formatCurrency(ev.spent)}</div>
        </div>
        <div class="budget-stat">
          <div class="budget-stat-label">Remaining</div>
          <div class="budget-stat-value ${ev.remaining < 0 ? 'text-danger' : 'text-success'}">${formatCurrency(ev.remaining)}</div>
        </div>
      </div>

      <div class="threshold-note">
        ${escapeHtml(formatBudgetAlertText(ev, state.budget.year, state.budget.month))}
      </div>
    `;
  }

  function renderDashboard() {
    const totals = computeTotals();
    const activeYm = state.budget.isSet
      ? { year: state.budget.year, month: state.budget.month }
      : parseYearMonth(getCurrentMonthISO());
    const ev = evaluateBudget(activeYm.year, activeYm.month);
    const monthSummary = computeSummary(activeYm.year, activeYm.month);

    const alertEl = document.getElementById('dashboardAlert');
    if (ev.level === 'WARNING' || ev.level === 'EXCEEDED') {
      alertEl.className = `alert-banner ${ev.level === 'EXCEEDED' ? 'exceeded' : 'warning'}`;
      alertEl.innerHTML = `
        <span>${escapeHtml(formatBudgetAlertText(ev, activeYm.year, activeYm.month))}</span>
        <button type="button" class="link-btn" id="dashAdjustBudgetBtn">Adjust Budget</button>
      `;
      document.getElementById('dashAdjustBudgetBtn').onclick = () => switchView('budget');
    } else {
      alertEl.className = 'alert-banner hidden';
    }

    const kpis = [
      { label: 'Total Income', value: formatCurrency(totals.totalIncome), cls: 'text-success', meta: 'All recorded income' },
      { label: 'Total Expenses', value: formatCurrency(totals.totalExpense), cls: 'text-danger', meta: 'All recorded expenses' },
      { label: 'Current Balance', value: formatCurrency(totals.balance), cls: totals.balance < 0 ? 'text-danger' : '', meta: `${state.transactions.length} total record(s)` },
      {
        label: 'Monthly Budget',
        value: state.budget.isSet ? formatCurrency(state.budget.amount) : 'Not Set',
        cls: 'text-primary',
        meta: state.budget.isSet ? formatMonthLabel(state.budget.year, state.budget.month) : 'Configure in Budget tab'
      },
      {
        label: 'Budget Remaining',
        value: state.budget.isSet ? formatCurrency(ev.remaining) : 'N/A',
        cls: state.budget.isSet && ev.remaining < 0 ? 'text-danger' : '',
        meta: state.budget.isSet ? `${(ev.ratio * 100).toFixed(1)}% used` : 'No budget active'
      }
    ];

    document.getElementById('dashboardKpis').innerHTML = kpis.map((k) => `
      <div class="kpi-card">
        <div class="kpi-label">${k.label}</div>
        <div class="kpi-value ${k.cls}">${k.value}</div>
        <div class="kpi-meta">${k.meta}</div>
      </div>
    `).join('');

    document.getElementById('dashCatHeading').textContent =
      `Category-wise Spending (${formatMonthLabel(activeYm.year, activeYm.month)})`;
    renderDonut(monthSummary.categoryTotals, monthSummary.totalExpense);

    const budgetCard = document.getElementById('dashboardBudgetCard');
    budgetCard.innerHTML = renderBudgetMeterHtml(ev);
    const inlineGo = budgetCard.querySelector('[data-inline-goto]');
    if (inlineGo) inlineGo.onclick = () => switchView(inlineGo.dataset.inlineGoto);

    const recent = [...state.transactions]
      .sort((a, b) => b.date.localeCompare(a.date) || b.id - a.id)
      .slice(0, 6);
    renderTransactionTable(recent, document.getElementById('recentTableWrap'), false);
  }

  /* ---------------- Rendering: Transactions ---------------- */

  function getFilteredTransactions() {
    const query = document.getElementById('searchInput').value.trim().toLowerCase();
    const typeFilter = document.getElementById('typeFilter').value;
    const catFilter = document.getElementById('categoryFilter').value;
    const monthFilter = document.getElementById('monthFilter').value;

    return state.transactions
      .filter((txn) => {
        if (typeFilter !== 'ALL' && txn.type !== typeFilter) return false;
        if (catFilter !== 'ALL' && (txn.type !== 'EXP' || txn.category !== catFilter)) return false;
        if (monthFilter && !txn.date.startsWith(monthFilter)) return false;
        if (query) {
          const hay = `${txn.id} ${txn.type} ${txn.category} ${txn.title} ${txn.desc} ${txn.date}`.toLowerCase();
          if (!hay.includes(query)) return false;
        }
        return true;
      })
      .sort((a, b) => b.date.localeCompare(a.date) || b.id - a.id);
  }

  function renderTransactionsView() {
    const rows = getFilteredTransactions();
    renderTransactionTable(rows, document.getElementById('allTableWrap'), true);

    let inc = 0;
    let exp = 0;
    for (const r of rows) {
      if (r.type === 'INC') inc += r.amount;
      else exp += r.amount;
    }

    document.getElementById('transactionsSummary').innerHTML = `
      <span>Showing <strong>${rows.length}</strong> record(s)</span>
      <span>Income: <strong class="text-success">${formatCurrency(inc)}</strong></span>
      <span>Expenses: <strong class="text-danger">${formatCurrency(exp)}</strong></span>
      <span>Net: <strong>${formatCurrency(inc - exp)}</strong></span>
    `;
  }

  /* ---------------- Rendering: Monthly Report ---------------- */

  function renderReportsView() {
    const monthInput = document.getElementById('reportMonth');
    if (!monthInput.value) monthInput.value = getCurrentMonthISO();
    const { year, month } = parseYearMonth(monthInput.value);
    const s = computeSummary(year, month);
    const container = document.getElementById('reportContent');

    if (s.incomeCount === 0 && s.expenseCount === 0) {
      container.innerHTML = `
        <div class="card empty-state">
          No transactions recorded for <strong>${formatMonthLabel(year, month)}</strong>.
        </div>
      `;
      return;
    }

    const savingsRate = s.totalIncome > 0
      ? `${((s.savings / s.totalIncome) * 100).toFixed(1)}% of income`
      : 'No income recorded';

    const hasMonthBudget = state.budget.isSet &&
      state.budget.year === year && state.budget.month === month;
    const budgetAmt = hasMonthBudget ? state.budget.amount : 0;
    const maxBar = Math.max(s.totalIncome, s.totalExpense, budgetAmt, 1);

    const catBars = CATEGORIES.map((c) => {
      const val = s.categoryTotals[c.name] || 0;
      const pct = s.totalExpense > 0 ? (val / s.totalExpense) * 100 : 0;
      return `
        <div class="bar-row">
          <div class="bar-row-top">
            <span><strong>${escapeHtml(c.name)}</strong></span>
            <span class="text-muted">${formatCurrency(val)} (${pct.toFixed(1)}%)</span>
          </div>
          <div class="bar-track">
            <div class="bar-fill" style="width:${Math.min(100, pct)}%; background:${c.color}"></div>
          </div>
        </div>
      `;
    }).join('');

    container.innerHTML = `
      <div class="report-kpi-grid">
        <div class="kpi-card">
          <div class="kpi-label">Monthly Income</div>
          <div class="kpi-value text-success">${formatCurrency(s.totalIncome)}</div>
          <div class="kpi-meta">${s.incomeCount} income record(s)</div>
        </div>
        <div class="kpi-card">
          <div class="kpi-label">Monthly Expenses</div>
          <div class="kpi-value text-danger">${formatCurrency(s.totalExpense)}</div>
          <div class="kpi-meta">${s.expenseCount} expense record(s)</div>
        </div>
        <div class="kpi-card">
          <div class="kpi-label">Monthly Savings</div>
          <div class="kpi-value ${s.savings < 0 ? 'text-danger' : ''}">${formatCurrency(s.savings)}</div>
          <div class="kpi-meta">${savingsRate}</div>
        </div>
        <div class="kpi-card">
          <div class="kpi-label">Transaction Count</div>
          <div class="kpi-value">${s.incomeCount + s.expenseCount}</div>
          <div class="kpi-meta">Income: ${s.incomeCount} · Expense: ${s.expenseCount}</div>
        </div>
      </div>

      <div class="two-col">
        <div class="card">
          <div class="card-header">
            <h2 class="card-title">Category-wise Breakdown — ${formatMonthLabel(year, month)}</h2>
          </div>
          ${catBars}
        </div>

        <div class="card" style="display:flex; flex-direction:column; gap:18px;">
          <div>
            <div class="card-header">
              <h2 class="card-title">Income vs Expenses${hasMonthBudget ? ' vs Budget' : ''}</h2>
            </div>
            <div class="compare-chart">
              <div class="compare-col">
                <span class="compare-val text-success">${formatCurrency(s.totalIncome)}</span>
                <div class="compare-bar" style="height:${Math.round((s.totalIncome / maxBar) * 120)}px; background:var(--success)"></div>
                <span class="compare-label">Income</span>
              </div>
              <div class="compare-col">
                <span class="compare-val text-danger">${formatCurrency(s.totalExpense)}</span>
                <div class="compare-bar" style="height:${Math.round((s.totalExpense / maxBar) * 120)}px; background:var(--danger)"></div>
                <span class="compare-label">Expenses</span>
              </div>
              ${hasMonthBudget ? `
                <div class="compare-col">
                  <span class="compare-val text-primary">${formatCurrency(budgetAmt)}</span>
                  <div class="compare-bar" style="height:${Math.round((budgetAmt / maxBar) * 120)}px; background:var(--primary)"></div>
                  <span class="compare-label">Budget</span>
                </div>
              ` : ''}
            </div>
          </div>

          <div>
            <h3 class="section-mini-title">Highest Expense</h3>
            ${s.highestExpense ? `
              <div class="budget-stat">
                <div class="budget-stat-value text-danger" style="font-size:18px;">${formatCurrency(s.highestExpense.amount)}</div>
                <div style="font-weight:600; margin-top:4px;">${escapeHtml(s.highestExpense.title)}</div>
                <div class="text-muted" style="font-size:12px;">
                  ${escapeHtml(s.highestExpense.category)} · ${s.highestExpense.date}
                  ${s.highestExpense.desc ? ` — ${escapeHtml(s.highestExpense.desc)}` : ''}
                </div>
              </div>
            ` : `<div class="text-muted" style="font-size:13px;">No expenses recorded in this month.</div>`}
          </div>
        </div>
      </div>
    `;
  }

  /* ---------------- Rendering: Categories ---------------- */

  function renderCategoriesView() {
    const monthInput = document.getElementById('categoryMonth');
    if (!monthInput.value) monthInput.value = getCurrentMonthISO();
    monthInput.disabled = categoryScope === 'all';

    let summary;
    if (categoryScope === 'all') {
      summary = computeSummary(null, null);
    } else {
      const { year, month } = parseYearMonth(monthInput.value);
      summary = computeSummary(year, month);
    }

    const sorted = [...CATEGORIES].sort(
      (a, b) => (summary.categoryTotals[b.name] || 0) - (summary.categoryTotals[a.name] || 0)
    );

    document.getElementById('categoriesGrid').innerHTML = sorted.map((c) => {
      const amount = summary.categoryTotals[c.name] || 0;
      const count = summary.categoryCounts[c.name] || 0;
      const pct = summary.totalExpense > 0 ? (amount / summary.totalExpense) * 100 : 0;

      return `
        <div class="cat-card">
          <div class="cat-card-top">
            <div class="cat-dot-title">
              <span class="legend-dot" style="background:${c.color}"></span>
              <span>${escapeHtml(c.name)}</span>
            </div>
            <span class="badge badge-neutral">${pct.toFixed(1)}%</span>
          </div>
          <div class="cat-amount">${formatCurrency(amount)}</div>
          <div class="bar-track">
            <div class="bar-fill" style="width:${Math.min(100, pct)}%; background:${c.color}"></div>
          </div>
          <div class="cat-meta">
            <span>${count} expense${count === 1 ? '' : 's'}</span>
            <span>${categoryScope === 'all' ? 'All Time' : monthInput.value}</span>
          </div>
        </div>
      `;
    }).join('');
  }

  /* ---------------- Rendering: Budget ---------------- */

  function renderBudgetView() {
    const amountEl = document.getElementById('budgetAmount');
    const monthEl = document.getElementById('budgetMonth');

    if (state.budget.isSet) {
      if (!amountEl.matches(':focus')) amountEl.value = String(state.budget.amount);
      if (!monthEl.matches(':focus')) monthEl.value = formatYearMonth(state.budget.year, state.budget.month);
    } else if (!monthEl.value) {
      monthEl.value = getCurrentMonthISO();
    }

    const ev = state.budget.isSet
      ? evaluateBudget(state.budget.year, state.budget.month)
      : { level: 'NOT_SET', spent: 0, remaining: 0, ratio: 0 };

    const panel = document.getElementById('budgetStatusPanel');
    panel.innerHTML = renderBudgetMeterHtml(ev);
    const inlineGo = panel.querySelector('[data-inline-goto]');
    if (inlineGo) inlineGo.classList.add('hidden');
  }

  function renderAll() {
    document.getElementById('currencyToggleBtn').textContent = state.asciiCurrency ? 'Rs. ASCII' : '₹ INR';
    renderDashboard();
    renderTransactionsView();
    renderReportsView();
    renderCategoriesView();
    renderBudgetView();
  }

  /* ---------------- Form & Action Handlers ---------------- */

  function syncAddTypeUI() {
    const isInc = addType === 'INC';
    document.getElementById('pickIncomeBtn').classList.toggle('active', isInc);
    document.getElementById('pickExpenseBtn').classList.toggle('active', !isInc);
    document.getElementById('categoryFieldWrap').classList.toggle('hidden', isInc);
    document.getElementById('txnTitleLabel').textContent = isInc ? 'Income Source *' : 'Expense Title *';
    document.getElementById('txnTitle').placeholder = isInc
      ? 'e.g., Salary, Freelance, Scholarship'
      : 'e.g., Lunch, Metro Pass';
  }

  function exportToCsv() {
    const rows = getFilteredTransactions();
    if (!rows.length) {
      showToast('No transactions to export.', 'warn');
      return;
    }

    const csvCell = (val) => `"${String(val).replace(/"/g, '""')}"`;
    const header = ['ID', 'Type', 'Category', 'Title', 'Amount', 'Date', 'Description'];
    const lines = [
      header.join(','),
      ...rows.map((t) => [
        t.id,
        t.type,
        t.type === 'INC' ? t.title : t.category,
        t.title,
        t.amount.toFixed(2),
        t.date,
        t.desc || ''
      ].map(csvCell).join(','))
    ];

    const blob = new Blob([lines.join('\n')], { type: 'text/csv;charset=utf-8;' });
    const url = URL.createObjectURL(blob);
    const link = document.createElement('a');
    link.href = url;
    link.download = `expenses_${getTodayISO()}.csv`;
    document.body.appendChild(link);
    link.click();
    link.remove();
    URL.revokeObjectURL(url);
    showToast(`Exported ${rows.length} transaction(s) to CSV.`, 'ok');
  }

  function setBudgetValue(amount, ymStr) {
    const errEl = document.getElementById('budgetFormError');
    errEl.classList.add('hidden');

    if (!Number.isFinite(amount) || amount <= 0) {
      errEl.textContent = 'Error: Monthly budget amount must be greater than zero.';
      errEl.classList.remove('hidden');
      return;
    }

    const { year, month } = parseYearMonth(ymStr);
    state.budget = {
      isSet: true,
      amount: Math.round(amount * 100) / 100,
      year,
      month,
      updatedOn: getTodayISO()
    };
    saveState();

    const ev = evaluateBudget(year, month);
    const kind = ev.level === 'EXCEEDED' ? 'error' : ev.level === 'WARNING' ? 'warn' : 'ok';
    showToast(`Budget set to ${formatCurrency(state.budget.amount)} for ${formatMonthLabel(year, month)}. ${ev.level !== 'OK' ? formatBudgetAlertText(ev, year, month) : ''}`.trim(), kind);
    renderAll();
  }

  function init() {
    // Theme init
    const savedTheme = localStorage.getItem(THEME_KEY) || 'light';
    applyTheme(savedTheme);

    // Populate category dropdowns
    const catFilter = document.getElementById('categoryFilter');
    const txnCategory = document.getElementById('txnCategory');
    for (const c of CATEGORIES) {
      catFilter.insertAdjacentHTML('beforeend', `<option value="${c.name}">${c.name}</option>`);
      txnCategory.insertAdjacentHTML('beforeend', `<option value="${c.name}">${c.name}</option>`);
    }

    // Default date/month inputs
    const today = getTodayISO();
    const curMonth = getCurrentMonthISO();
    document.getElementById('txnDate').value = today;
    document.getElementById('reportMonth').value = curMonth;
    document.getElementById('categoryMonth').value = curMonth;
    document.getElementById('budgetMonth').value = state.budget.isSet
      ? formatYearMonth(state.budget.year, state.budget.month)
      : curMonth;

    // Navigation
    document.querySelectorAll('.nav-item').forEach((btn) => {
      btn.addEventListener('click', () => switchView(btn.dataset.view));
    });
    document.querySelectorAll('[data-goto]').forEach((btn) => {
      btn.addEventListener('click', () => switchView(btn.dataset.goto));
    });
    document.getElementById('quickAddBtn').addEventListener('click', () => switchView('add'));

    // Topbar toggles
    document.getElementById('themeToggleBtn').addEventListener('click', () => {
      const next = document.documentElement.getAttribute('data-theme') === 'dark' ? 'light' : 'dark';
      applyTheme(next);
    });
    document.getElementById('currencyToggleBtn').addEventListener('click', () => {
      state.asciiCurrency = !state.asciiCurrency;
      saveState();
      renderAll();
    });

    // Toast dismiss
    document.getElementById('toastCloseBtn').addEventListener('click', hideToast);

    // Modal
    document.getElementById('confirmCancelBtn').addEventListener('click', closeConfirm);
    document.getElementById('confirmOkBtn').addEventListener('click', () => {
      const fn = pendingConfirmCallback;
      closeConfirm();
      if (fn) fn();
    });
    document.getElementById('confirmModal').addEventListener('click', (e) => {
      if (e.target.id === 'confirmModal') closeConfirm();
    });

    // Transaction filters & CSV
    ['searchInput', 'typeFilter', 'categoryFilter', 'monthFilter'].forEach((id) => {
      document.getElementById(id).addEventListener('input', renderTransactionsView);
      document.getElementById(id).addEventListener('change', renderTransactionsView);
    });
    document.getElementById('clearFiltersBtn').addEventListener('click', () => {
      document.getElementById('searchInput').value = '';
      document.getElementById('typeFilter').value = 'ALL';
      document.getElementById('categoryFilter').value = 'ALL';
      document.getElementById('monthFilter').value = '';
      renderTransactionsView();
    });
    document.getElementById('exportCsvBtn').addEventListener('click', exportToCsv);

    // Add Transaction Form
    document.getElementById('pickIncomeBtn').addEventListener('click', () => {
      addType = 'INC';
      syncAddTypeUI();
    });
    document.getElementById('pickExpenseBtn').addEventListener('click', () => {
      addType = 'EXP';
      syncAddTypeUI();
    });
    document.getElementById('resetFormBtn').addEventListener('click', () => {
      document.getElementById('addFormError').classList.add('hidden');
      setTimeout(() => {
        document.getElementById('txnDate').value = getTodayISO();
      }, 0);
    });
    document.getElementById('addTxnForm').addEventListener('submit', (e) => {
      e.preventDefault();
      const errEl = document.getElementById('addFormError');
      errEl.classList.add('hidden');

      const title = document.getElementById('txnTitle').value.trim();
      const amount = Number(document.getElementById('txnAmount').value);
      const date = document.getElementById('txnDate').value.trim();
      const category = addType === 'INC' ? 'Other' : document.getElementById('txnCategory').value;
      const desc = document.getElementById('txnDesc').value.trim();

      if (!title) {
        errEl.textContent = 'Error: Title/Source cannot be empty.';
        errEl.classList.remove('hidden');
        return;
      }
      if (!Number.isFinite(amount) || amount <= 0) {
        errEl.textContent = 'Error: Amount must be greater than zero.';
        errEl.classList.remove('hidden');
        return;
      }
      if (!isValidDateString(date)) {
        errEl.textContent = 'Error: Enter a valid calendar date in YYYY-MM-DD format.';
        errEl.classList.remove('hidden');
        return;
      }

      const txn = {
        id: state.nextId++,
        type: addType,
        category,
        title,
        desc,
        amount: Math.round(amount * 100) / 100,
        date
      };
      state.transactions.push(txn);
      saveState();

      document.getElementById('txnTitle').value = '';
      document.getElementById('txnAmount').value = '';
      document.getElementById('txnDesc').value = '';
      document.getElementById('txnDate').value = getTodayISO();

      const [y, m] = date.split('-').map(Number);
      const matchesBudget = state.budget.isSet &&
        state.budget.year === y && state.budget.month === m;

      if (addType === 'EXP' && matchesBudget) {
        const ev = evaluateBudget(y, m);
        if (ev.level === 'EXCEEDED' || ev.level === 'WARNING') {
          showToast(
            `Saved expense #${txn.id}. ${formatBudgetAlertText(ev, y, m)}`,
            ev.level === 'EXCEEDED' ? 'error' : 'warn',
            'Adjust Budget',
            () => switchView('budget')
          );
          renderAll();
          return;
        }
      }

      showToast(
        `Success: ${addType === 'INC' ? 'Income' : 'Expense'} added (#${txn.id}, ${formatCurrency(txn.amount)}).`,
        'ok'
      );
      renderAll();
    });

    // Reports
    document.getElementById('reportMonth').addEventListener('change', renderReportsView);
    document.getElementById('printReportBtn').addEventListener('click', () => window.print());

    // Categories
    document.getElementById('scopeMonthBtn').addEventListener('click', () => {
      categoryScope = 'month';
      document.getElementById('scopeMonthBtn').classList.add('active');
      document.getElementById('scopeAllBtn').classList.remove('active');
      renderCategoriesView();
    });
    document.getElementById('scopeAllBtn').addEventListener('click', () => {
      categoryScope = 'all';
      document.getElementById('scopeAllBtn').classList.add('active');
      document.getElementById('scopeMonthBtn').classList.remove('active');
      renderCategoriesView();
    });
    document.getElementById('categoryMonth').addEventListener('change', renderCategoriesView);

    // Budget form & presets
    document.getElementById('budgetForm').addEventListener('submit', (e) => {
      e.preventDefault();
      setBudgetValue(
        Number(document.getElementById('budgetAmount').value),
        document.getElementById('budgetMonth').value || getCurrentMonthISO()
      );
    });
    document.getElementById('clearBudgetBtn').addEventListener('click', () => {
      state.budget = { isSet: false, amount: 0, year: 0, month: 0, updatedOn: '' };
      saveState();
      showToast('Monthly budget removed.', 'ok');
      renderAll();
    });
    document.getElementById('presetOkBtn').addEventListener('click', () => {
      setBudgetValue(20000, document.getElementById('budgetMonth').value || getCurrentMonthISO());
    });
    document.getElementById('presetWarnBtn').addEventListener('click', () => {
      setBudgetValue(15000, document.getElementById('budgetMonth').value || getCurrentMonthISO());
    });
    document.getElementById('presetAlertBtn').addEventListener('click', () => {
      setBudgetValue(10000, document.getElementById('budgetMonth').value || getCurrentMonthISO());
    });

    // Sample & Data controls
    document.getElementById('loadSampleBtn').addEventListener('click', () => {
      state = createSampleState();
      saveState();
      document.getElementById('budgetAmount').value = String(state.budget.amount);
      document.getElementById('budgetMonth').value = formatYearMonth(state.budget.year, state.budget.month);
      showToast('Sample data loaded (₹25,000 income, ₹12,000 expenses, ₹15,000 budget).', 'ok');
      renderAll();
    });
    document.getElementById('clearAllDataBtn').addEventListener('click', () => {
      openConfirm(
        'Clear All Records?',
        'This will remove all transactions and budget settings stored in this browser.',
        () => {
          state = {
            transactions: [],
            nextId: 1,
            budget: { isSet: false, amount: 0, year: 0, month: 0, updatedOn: '' },
            asciiCurrency: state.asciiCurrency
          };
          saveState();
          showToast('All browser records cleared.', 'ok');
          renderAll();
        }
      );
    });

    syncAddTypeUI();
    renderAll();
  }

  document.addEventListener('DOMContentLoaded', init);
})();
