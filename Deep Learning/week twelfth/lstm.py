import torch
import torch.nn as nn


class RNNLSTMCell(nn.Module):

    def __init__(self, input_size, hidden_size):
        super().__init__()
        self.hidden_size = hidden_size
        # 一次性计算遗忘门(f)、输入门(i)、候选状态(g)、输出门(o)的线性变换
        self.x2h = nn.Linear(input_size, 4 * hidden_size)
        self.h2h = nn.Linear(hidden_size, 4 * hidden_size)

    def forward(
        self,
        x_t,
        h_prev,
        c_prev,
    ):
        gates = self.x2h(x_t) + self.h2h(h_prev)
        f_gate, i_gate, g_gate, o_gate = gates.chunk(4, dim=-1)

        f = torch.sigmoid(f_gate)
        i = torch.sigmoid(i_gate)
        g = torch.tanh(g_gate)
        o = torch.sigmoid(o_gate)

        c_t = f * c_prev + i * g
        h_t = o * torch.tanh(c_t)
        return h_t, c_t


class RNNLSTM(nn.Module):

    def __init__(
        self,
        input_size,
        hidden_size,
        num_layers = 2,
    ):
        super().__init__()
        self.hidden_size = hidden_size
        self.num_layers = num_layers
        self.cells = nn.ModuleList([
            RNNLSTMCell(
                input_size if layer_idx == 0 else hidden_size,
                hidden_size,
            )
            for layer_idx in range(num_layers)
        ])
        self.fc = nn.Linear(hidden_size, 1)

    def forward(self, x):
        batch_size, seq_len, _ = x.size()
        device = x.device
        dtype = x.dtype

        layer_input = x
        for cell in self.cells:
            h_t = torch.zeros(
                batch_size, self.hidden_size, device=device, dtype=dtype
            )
            c_t = torch.zeros(
                batch_size, self.hidden_size, device=device, dtype=dtype
            )
            outputs = []

            for t in range(seq_len):
                h_t, c_t = cell(layer_input[:, t, :], h_t, c_t)
                outputs.append(h_t.unsqueeze(1))

            layer_input = torch.cat(outputs, dim=1)

        last_hidden = layer_input[:, -1, :]
        return self.fc(last_hidden)
