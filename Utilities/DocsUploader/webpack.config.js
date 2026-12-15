const path = require("path");
const entry = path.resolve(__dirname, "Src", "selector.js");

module.exports = {
  entry,
  output: {
    path: path.resolve(__dirname, "Dist"),
    filename: "paraview-version.js",
    // Emit bare asset file names (e.g. "<hash>.png"); selector.js prefixes
    // them with "/paraview-docs/". Webpack 5 would otherwise default to "auto".
    publicPath: ""
  },
  module: {
    rules: [
      {
        test: entry,
        use: [{ loader: "expose-loader", options: { exposes: "PV" } }]
      },
      {
        test: /\.js$/,
        use: [{ loader: "babel-loader", options: { presets: ["@babel/preset-env"] } }]
      },
      {
        test: /\.css$/,
        use: [{ loader: "style-loader" }, { loader: "css-loader" }]
      },
      {
        test: /\.(png|jpg|gif)$/,
        use: [
          {
            loader: "file-loader",
            options: {
              limit: 60000,
            }
          }
        ]
      }
    ]
  }
};
