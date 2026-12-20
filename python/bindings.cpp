// pybind11 module `orderbook`. Python drives the same MatchingEngine the C++
// tests use. Prices stay integer ticks.

#include <pybind11/pybind11.h>
#include <pybind11/stl.h>

#include <stdexcept>
#include <string>

#include "orderbook/matching.hpp"
#include "orderbook/replay.hpp"

namespace py = pybind11;

namespace {

orderbook::Side parse_side(const std::string& side) {
    if (side == "B" || side == "Buy") {
        return orderbook::Side::Buy;
    }
    if (side == "S" || side == "Sell") {
        return orderbook::Side::Sell;
    }
    throw std::invalid_argument("side must be B or S");
}

py::dict trade_to_dict(const orderbook::Trade& trade) {
    py::dict out;
    out["aggressor_id"] = trade.aggressor_id.value;
    out["resting_id"] = trade.resting_id.value;
    out["price_ticks"] = trade.price.ticks;
    out["quantity"] = trade.quantity.value;
    out["aggressor_side"] = trade.aggressor_side == orderbook::Side::Buy ? "B" : "S";
    return out;
}

py::dict result_to_dict(const orderbook::SubmitResult& result) {
    py::dict out;
    out["accepted"] = result.accepted();
    out["error"] = result.error.has_value() ? std::string(orderbook::to_string(*result.error)) : "";
    py::list trades;
    for (const orderbook::Trade& trade : result.trades) {
        trades.append(trade_to_dict(trade));
    }
    out["trades"] = trades;
    out["unfilled"] = result.unfilled.value;
    out["rested"] = result.rested;
    return out;
}

}  // namespace

PYBIND11_MODULE(orderbook, module) {
    module.doc() = "C++ matching engine, driven from Python. Prices are integer ticks.";

    py::class_<orderbook::MatchingEngine>(module, "MatchingEngine")
        .def(py::init<>())
        .def(
            "submit_limit",
            [](orderbook::MatchingEngine& engine, std::uint64_t id, const std::string& side,
               std::int64_t price_ticks, std::int64_t quantity) {
                return result_to_dict(engine.submit(orderbook::Order::limit(
                    orderbook::OrderId{id}, parse_side(side), orderbook::Price{price_ticks},
                    orderbook::Quantity{quantity})));
            },
            py::arg("id"), py::arg("side"), py::arg("price_ticks"), py::arg("quantity"))
        .def(
            "submit_market",
            [](orderbook::MatchingEngine& engine, std::uint64_t id, const std::string& side,
               std::int64_t quantity) {
                return result_to_dict(engine.submit(orderbook::Order::market(
                    orderbook::OrderId{id}, parse_side(side), orderbook::Quantity{quantity})));
            },
            py::arg("id"), py::arg("side"), py::arg("quantity"))
        .def(
            "cancel",
            [](orderbook::MatchingEngine& engine, std::uint64_t id) {
                const auto error = engine.cancel(orderbook::OrderId{id});
                return error.has_value() ? std::string(orderbook::to_string(*error)) : std::string{};
            },
            py::arg("id"))
        .def(
            "modify",
            [](orderbook::MatchingEngine& engine, std::uint64_t id, std::int64_t price_ticks,
               std::int64_t quantity) {
                return result_to_dict(engine.modify(orderbook::OrderId{id},
                                                    orderbook::Price{price_ticks},
                                                    orderbook::Quantity{quantity}));
            },
            py::arg("id"), py::arg("price_ticks"), py::arg("quantity"))
        .def("best_bid",
             [](const orderbook::MatchingEngine& engine) -> py::object {
                 const auto price = engine.book().best_bid();
                 if (!price.has_value()) {
                     return py::none();
                 }
                 return py::int_(price->ticks);
             })
        .def("best_ask",
             [](const orderbook::MatchingEngine& engine) -> py::object {
                 const auto price = engine.book().best_ask();
                 if (!price.has_value()) {
                     return py::none();
                 }
                 return py::int_(price->ticks);
             })
        .def("order_count",
             [](const orderbook::MatchingEngine& engine) { return engine.book().order_count(); });

    module.def(
        "replay_file",
        [](const std::string& path) {
            std::string error;
            const std::vector<orderbook::Message> messages = orderbook::load_messages(path, error);
            if (!error.empty()) {
                throw std::runtime_error(error);
            }
            orderbook::MatchingEngine engine;
            const orderbook::ReplayResult result = orderbook::replay(engine, messages);
            py::dict out;
            py::list trades;
            for (const orderbook::Trade& trade : result.trades) {
                trades.append(trade_to_dict(trade));
            }
            out["trades"] = trades;
            out["applied"] = result.applied;
            out["rejected"] = result.rejected;
            return out;
        },
        py::arg("path"));
}
