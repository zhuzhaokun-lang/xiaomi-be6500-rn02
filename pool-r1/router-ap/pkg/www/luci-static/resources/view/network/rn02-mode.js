'use strict';
'require view';
'require fs';
'require ui';

var helper = '/usr/libexec/rn02-mode';
var errors = {
    pending: '还有未应用的设置，请先保存并应用或撤销更改。',
    busy: '正在处理上一次请求，请稍后刷新。',
    stale: '设备状态已改变，请刷新后再试。',
    backup: '备份校验失败，已停止切换。',
    layout: '网桥、网口或 DHCP 配置与 RN02 默认布局不符，已停止切换。',
    pool: '共享存储未正常挂载，已停止切换。',
    startup: '切换服务没有启用，请检查系统启动项。',
    space: '可写空间不足，至少需要 512 KiB。',
    verify: '配置校验失败，请检查网络设置。'
};
function note(text) { return E('p', {}, [text]); }
function row(label, value) {
    return E('div', { 'class': 'cbi-value' }, [
        E('div', { 'class': 'cbi-value-title' }, [label]),
        E('div', { 'class': 'cbi-value-field' }, [E('strong', {}, [value])])
    ]);
}
function promptSwitch(ap, info) {
    var action = ap ? '切回路由' : '切换到 AP';
    var target = ap ? 'router' : 'ap';
    var after = ap
        ? '重启后重新连接网络，管理地址恢复为 ' + info.router + '。'
        : '重启后重新连接 Wi-Fi 或网线。在主路由的 DHCP 租约中找 rn02-ap，使用它的 IPv4 地址进入后台。';
    var confirm = E('button', { 'class': 'btn cbi-button cbi-button-apply' }, ['确认并重启']);
    var cancel = E('button', { 'class': 'btn', 'click': ui.hideModal }, ['取消']);
    confirm.addEventListener('click', function() {
        cancel.disabled = confirm.disabled = true;
        fs.exec(helper, [target]).then(function(r) {
            var msg = (r.stdout || '').trim();
            if (r.code !== 0 || msg !== 'queued') {
                ui.hideModal();
                ui.addNotification(null, note(errors[msg] || '未能确认切换。请刷新页面核对状态。'), 'error');
                return;
            }
            ui.showModal('设备即将重启', [
                note(after),
                note(ap ? '第 4 口恢复为 WAN。' : '若约 60 秒仍无地址，电脑直连并手动设置 192.168.31.2/24，访问 192.168.31.1。'),
                note('请保持供电。')
            ]);
        }).catch(function() {
            ui.hideModal();
            ui.addNotification(null, note('连接已中断。请等待设备重启后检查状态，勿重复提交。'), 'warning');
        });
    });
    ui.showModal(action, [
        note('请只接一根上联网线，从主路由的 LAN 口接到本机第 4 口。不要直连桥接光猫或公网。'),
        note(ap ? '将恢复切换前的网络、DHCP 和防火墙设置。AP 期间对这三项的更改会被覆盖。'
                : '四个网口和原有双频 Wi-Fi 接入同一局域网。本机停止分配 IP，由主路由负责。'),
        note(after),
        E('div', { 'class': 'right' }, [cancel, ' ', confirm])
    ]);
}
return view.extend({
    load: function() { return fs.exec(helper, ['status']); },
    render: function(data) {
        var s = {};
        if (data.code !== 0) return note('读取路由/AP 状态失败。');
        (data.stdout || '').split(/\n/).forEach(function(line) {
            var k = line.indexOf('=');
            if (k > 0) s[line.slice(0,k)] = line.slice(k+1);
        });
        var ap = s.mode === 'ap';
        var pending = ['to-ap', 'to-router'].indexOf(s.mode) >= 0;
        var valid = ap ? s.dhcp === '1' && s.proto === 'dhcp' && s.ports === 'lan1 lan2 lan3 wan'
                       : s.proto === 'static' && s.ports === 'lan1 lan2 lan3';
        var list = [
            E('h2', {}, ['路由/AP']),
            E('div', { 'class': 'cbi-section' }, [
                row('当前模式', pending ? '等待重启' : !valid ? '自定义网络' : ap ? '有线 AP' : '路由'),
                row('管理地址', s.address || (s.rescue ? s.rescue + '（直连维护）' : '等待分配')),
                row('管理 MAC', s.mac || '—'),
                row('网口', ap && valid ? '1–4 口桥接' : (valid ? '1–3 口 LAN，4 口 WAN' : s.ports || '—')),
                row('LAN DHCP 服务', s.dhcp === '1' ? '关闭' : '按路由配置运行')
            ])
        ];
        if (pending) list.push(note('已保存切换请求。如果没有自动重启，请从系统菜单重启。'));
        else if (ap) list.push(note('主路由分配管理地址。切回路由后，后台恢复到 ' + s.router + '。'));
        else list.push(note('切换到 AP 后，主路由统一分配 IP，四个网口都能用。双频 Wi-Fi 名称和密码保持不变。'));
        if (!pending && (ap || valid)) {
            list.push(E('button', {
                'class': 'btn cbi-button cbi-button-apply',
                'click': function() { promptSwitch(ap, s); }
            }, [ap ? '切回路由' : '切换到 AP']));
        }
        list.push(note('AP 连续约 60 秒没有上级分配的 IPv4 地址时，临时启用 192.168.31.1。直连电脑可手动设为 192.168.31.2/24。获取地址后自动撤下备用地址。'));
        return E('div', {}, list);
    },
    handleSave: null,
    handleSaveApply: null,
    handleReset: null
});
